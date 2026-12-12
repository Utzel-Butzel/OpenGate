// Canon EOS 5D Mark II | private LAN, USB host, no photo transfer.
// Protocol references: github.com/gphoto/libgphoto2/tree/master/camlibs/ptp2
// ptp.h (codes), ptp-pack.c (events), library.c (release), config.c (settings).
#include <Arduino.h>
#include <WiFi.h>
#include <WebServer.h>
#include <Preferences.h>
#include <usb/usb_host.h>
#include <esp_intr_alloc.h>

namespace {
WebServer api(80);
const char *headers[] = {"X-OpenGate"};
usb_host_client_handle_t client;
usb_device_handle_t camera;
usb_transfer_t *transfer;
uint8_t address, iface, bulkIn, bulkOut;
bool claimed, gone, pending, broken, online, serving;
const char *state = "disconnected";
uint32_t tx, lastPoll, lastWifi;
uint16_t response, lastError;
constexpr uint16_t INFO=0x1001, OPEN=0x1002, SET=0x9110, REMOTE=0x9114,
  EVENTS=0x9115, POLL=0x9116, PRESS=0x9128, RELEASE=0x9129;
constexpr uint32_t UNKNOWN = 0xffffffff;
constexpr size_t CHUNK=1024;
uint8_t dataSet[32768];
size_t dataSize;

uint16_t u16(const uint8_t *p) { return p[0] | (p[1]<<8); }
uint32_t u32(const uint8_t *p) { return u16(p) | (uint32_t(u16(p+2))<<16); }
void put16(uint8_t *p, uint16_t v) { p[0]=v; p[1]=v>>8; }
void put32(uint8_t *p, uint32_t v) { put16(p,v); put16(p+2,v>>16); }

void hostTask(void *) {
  for (;;) {
    uint32_t flags=0;
    usb_host_lib_handle_events(portMAX_DELAY, &flags);
  }
}
// Client callbacks run only from the Arduino task's event pump.
void deviceEvent(const usb_host_client_event_msg_t *e, void *) {
  if (e->event==USB_HOST_CLIENT_EVENT_NEW_DEV) address=e->new_dev.address;
  if (e->event==USB_HOST_CLIENT_EVENT_DEV_GONE && camera==e->dev_gone.dev_hdl)
    gone=true;
}
void completed(usb_transfer_t *) { pending=false; }
bool fault() {
  broken=true;
  online=false;
  state="reconnect_usb";
  return false;
}
bool io(uint8_t ep, size_t count, uint32_t start) {
  if (pending || broken || gone || !camera || count>CHUNK) return false;
  transfer->device_handle=camera;
  transfer->bEndpointAddress=ep;
  transfer->callback=completed;
  transfer->num_bytes=count;
  if (usb_host_transfer_submit(transfer)!=ESP_OK) return fault();
  pending=true;
  while (pending) {
    usb_host_client_handle_events(client,pdMS_TO_TICKS(5));
    if (pending && (gone || millis()-start>12000)) {
      usb_host_endpoint_halt(camera,ep);
      usb_host_endpoint_flush(camera,ep);
      // The buffer stays allocated until the cancellation callback arrives.
      return fault();
    }
  }
  if (gone || transfer->status!=USB_TRANSFER_STATUS_COMPLETED ||
      (ep==bulkOut && size_t(transfer->actual_num_bytes)!=count)) return fault();
  return true;
}

void header(uint16_t kind,uint16_t op,uint32_t id,uint32_t size) {
  auto p=transfer->data_buffer;
  put32(p,size); put16(p+4,kind); put16(p+6,op); put32(p+8,id);
}
// One command, optional data phase and a matching response. Skip ZLPs.
// The response may follow a data container whose length is a multiple of 64.
bool command(uint16_t op, int argc=0, uint32_t a=0, uint32_t b=0) {
  response=0;
  if (broken || pending || gone || !camera) return false;
  const uint32_t id=tx++, start=millis();
  auto p=transfer->data_buffer;
  dataSize=0;
  header(1,op,id,12+4*argc);
  if (argc>0) put32(p+12,a);
  if (argc>1) put32(p+16,b);
  if (!io(bulkOut,12+4*argc,start)) return false;
  if (op==SET) {
    header(2,op,id,24);
    put32(p+12,12); put32(p+16,a); put32(p+20,b);
    if (!io(bulkOut,24,start)) return false;
  }
  bool received=false;
  while (millis()-start<12000) {
    if (!io(bulkIn,CHUNK,start)) return false;
    size_t n=transfer->actual_num_bytes;
    if (!n) continue;
    if (n<12 || u32(p+8)!=id) return fault();
    uint32_t len=u32(p);
    uint16_t kind=u16(p+4), code=u16(p+6);
    if (kind==3) {
      if (len!=n || len>32 || len%4) return fault();
      response=code;
      if (code!=0x2001) { lastError=code; return false; }
      if ((op==POLL || op==INFO) && !received) return fault();
      return true;
    }
    if (received || kind!=2 || (op!=POLL && op!=INFO) || code!=op ||
        len<n || len-12>sizeof(dataSet)) return fault();
    received=true;
    dataSize=n-12;
    memcpy(dataSet,p+12,dataSize);
    while (dataSize<len-12) {
      if (millis()-start>12000) return fault();
      if (!io(bulkIn,CHUNK,start)) return false;
      n=transfer->actual_num_bytes;
      if (!n || n>len-12-dataSize) return fault();
      memcpy(dataSet+dataSize,p,n);
      dataSize+=n;
    }
  }
  return fault();
}

// Standard PTP DeviceInfo: skip VendorExtensionDesc and FunctionalMode.
bool supports(uint16_t op) {
  if (dataSize<15) return false;
  size_t offset=11+2*dataSet[8];
  if (offset+4>dataSize) return false;
  uint32_t n=u32(dataSet+offset);
  offset+=4;
  if (n>(dataSize-offset)/2) return false;
  for (uint32_t i=0;i<n;i++) if (u16(dataSet+offset+2*i)==op) return true;
  return false;
}

struct Setting {
  const char *name;
  uint16_t prop;
  uint32_t current;
  uint16_t choices[128];
  size_t count;
};
Setting settings[]={{"iso",0xd103,UNKNOWN,{},0},{"aperture",0xd101,UNKNOWN,{},0},
                    {"shutter",0xd102,UNKNOWN,{},0}};
uint32_t mode, drive, destination, shots;
bool canWrite, canRelease, waiting;
uint32_t captureStarted, requestId, objects;
const char *captureState="idle";

void clearCamera() {
  for (auto &s:settings) { s.current=UNKNOWN; s.count=0; }
  mode=drive=destination=shots=UNKNOWN;
  online=canWrite=canRelease=false;
  if (waiting) captureState="unknown";
  waiting=false;
}
bool photoName(const uint8_t *p,size_t n) {
  size_t l=strnlen((const char*)p,n);
  if (l<5 || l==n) return false;
  const char *ext=(const char*)p+l-4;
  return !strcasecmp(ext,".jpg") || !strcasecmp(ext,".cr2");
}
bool events() {
  if (!command(POLL)) return false;
  size_t offset=0;
  while (offset<dataSize) {
    if (dataSize-offset<8) return fault();
    const auto p=dataSet+offset;
    uint32_t size=u32(p), type=u32(p+4);
    if (size<8 || size>dataSize-offset) return fault();
    offset+=size;
    if (type==0xc181 && size>40 && u32(p+12) && photoName(p+40,size-40)) {
      objects++;
      Serial.println("EOS5D2 PHOTO_OBJECT_ADDED");
      if (waiting) { waiting=false; captureState="photo_event"; }
    }
    if (size<12) continue;
    uint32_t prop=u32(p+8);
    if (type==0xc189 && size>=14) {
      uint32_t val=size>=16 ? u32(p+12) : u16(p+12);
      if (prop==0xd105) mode=uint16_t(val);
      if (prop==0xd106) drive=uint16_t(val);
      if (prop==0xd11c) destination=val;
      if (prop==0xd11b) shots=val;
      for (auto &s:settings) if (s.prop==prop) s.current=uint16_t(val);
    }
    if (type==0xc18a) for (auto &s:settings) if (s.prop==prop) {
      s.count=0;
      if (size<20 || u32(p+12)!=3) continue;
      uint32_t n=u32(p+16);
      if (n>128 || n>(size-20)/4) continue;
      for (uint32_t i=0;i<n;i++) s.choices[s.count++]=u16(p+20+4*i);
    }
  }
  return true;
}

bool findInterface(const usb_config_desc_t *cfg) {
  const uint8_t *p=(const uint8_t*)cfg;
  size_t left=cfg->wTotalLength;
  bool active=false;
  while (left>=2) {
    size_t n=p[0];
    if (n<2 || n>left) return false;
    if (p[1]==4 && n>=9) {
      active=p[3]==0 && p[5]==6 && p[6]==1 && p[7]==1;
      iface=p[2];
      bulkIn=bulkOut=0;
    } else if (active && p[1]==5 && n>=7 && (p[3]&3)==2 && (p[2]&15)) {
      if (p[2]&128) bulkIn=p[2]; else bulkOut=p[2];
      if (bulkIn && bulkOut) return true;
    }
    left-=n; p+=n;
  }
  return false;
}
void connectCamera() {
  const uint8_t addr=address;
  address=0;
  if (usb_host_device_open(client,addr,&camera)!=ESP_OK) return;
  clearCamera();
  gone=broken=false;
  tx=lastError=0;
  const usb_device_desc_t *device=nullptr;
  const usb_config_desc_t *cfg=nullptr;
  state="unsupported_device";
  if (usb_host_get_device_descriptor(camera,&device)!=ESP_OK ||
      device->idVendor!=0x04a9 || device->idProduct!=0x3199) return;
  state="interface_error";
  if (usb_host_get_active_config_descriptor(camera,&cfg)!=ESP_OK ||
      !findInterface(cfg) || usb_host_interface_claim(client,camera,iface,0)!=ESP_OK) return;
  claimed=true;
  state="session_error";
  if (!command(OPEN,1,1) || !command(INFO)) return;
  state="unsupported_ptp";
  if (!supports(REMOTE) || !supports(EVENTS) || !supports(POLL)) return;
  canWrite=supports(SET);
  canRelease=supports(PRESS) && supports(RELEASE);
  state="remote_error";
  if (!command(REMOTE,1,1) || !command(EVENTS,1,1) || !events()) return;
  online=true;
  state="connected";
  Serial.println("EOS5D2 SESSION_READY");
}
void pump() {
  if (!client) return;
  usb_host_client_handle_events(client,0);
  if (gone && !pending) {
    if (claimed && usb_host_interface_release(client,camera,iface)!=ESP_OK) return;
    claimed=false;
    if (usb_host_device_close(client,camera)!=ESP_OK) return;
    camera=nullptr; gone=false;
    clearCamera();
    state="disconnected";
    Serial.println("EOS5D2 DISCONNECTED");
  }
  if (!camera && address) connectCamera();
  if (online && !gone && millis()-lastPoll>=250) {
    lastPoll=millis();
    if (!events() && response!=0x2019) fault();
  }
  if (waiting && (broken || gone || millis()-captureStarted>45000)) {
    waiting=false;
    captureState="unknown";
  }
}

// Display labels. Only choices actually reported by this camera may be sent.
// Index within an exposure stop corresponds to offsets 0, 3, 4 and 5.
const char *label(uint16_t prop,uint32_t code) {
  static const char *iso[]={
    "50","64",nullptr,"80","100","125",nullptr,"160","200","250",nullptr,"320",
    "400","500",nullptr,"640","800","1000",nullptr,"1250","1600","2000",nullptr,"2500",
    "3200","4000",nullptr,"5000","6400","8000",nullptr,"10000",
    "12800","16000",nullptr,"20000","25600"};
  static const char *av[]={
    "1","1.1","1.2","1.2","1.4","1.6","1.8","1.8","2","2.2","2.5","2.5",
    "2.8","3.2","3.5","3.5","4","4.5","4.5","5","5.6","6.3","6.7","7.1",
    "8","9","9.5","10","11","13","13","14","16","18","19","20",
    "22","25","27","29","32","36","38","40","45","51","54","57","64"};
  static const char *tv[]={
    "30","25","20.3","20","15","13","10","10.3","8","6.3","6","5","4","3.2","3","2.5",
    "2","1.6","1.5","1.3","1","0.8","0.7","0.6","0.5","0.4","0.3","0.3",
    "1/4","1/5","1/6","1/6","1/8","1/10","1/10","1/13","1/15","1/20","1/20","1/25",
    "1/30","1/40","1/45","1/50","1/60","1/80","1/90","1/100","1/125","1/160","1/180",
    "1/200","1/250","1/320","1/350","1/400","1/500","1/640","1/750","1/800",
    "1/1000","1/1250","1/1500","1/1600","1/2000","1/2500","1/3000","1/3200",
    "1/4000","1/5000","1/6000","1/6400","1/8000"};
  if (!code && prop==0xd103) return "auto";
  uint32_t base=prop==0xd103 ? 0x40 : prop==0xd101 ? 8 : 16;
  if (code<base || code>160) return nullptr;
  const int offsets[]={0,-1,-1,1,2,3,-1,-1};
  int part=offsets[code%8];
  if (part<0) return nullptr;
  size_t k=(code-base)/8*4+part;
  if (prop==0xd103) return k<sizeof(iso)/sizeof(*iso) ? iso[k] : nullptr;
  if (prop==0xd101) return k<sizeof(av)/sizeof(*av) ? av[k] : nullptr;
  return k<sizeof(tv)/sizeof(*tv) ? tv[k] : nullptr;
}
const char *blockReason() {
  if (!online || gone) return "offline";
  if (waiting) return "pending";
  if (!canRelease) return "release_unsupported";
  if (mode!=3) return "select_manual";
  if (drive!=0) return "select_single";
  if (destination!=1 && destination!=2) return "check_card_target";
  if (shots==0 || shots==UNKNOWN) return "check_space";
  if (!label(settings[2].prop,settings[2].current)) return "check_shutter";
  return nullptr;
}
void reply(int status,const String &body) {
  api.sendHeader("Cache-Control","no-store");
  api.send(status,"application/json",body);
}
void errorReply(int status,const char *reason) {
  reply(status,String("{\"error\":\"")+reason+"\"}");
}
String quoted(const char *s) {
  return s ? String("\"")+s+"\"" : String("null");
}
void statusApi() {
  String out;
  out.reserve(300);
  out="{\"state\":"; out+=quoted(state);
  out+=",\"captureBlocked\":"; out+=quoted(blockReason());
  out+=",\"shotsLeft\":"; out+=online && shots!=UNKNOWN ? String(shots) : String("null");
  out+=",\"requestId\":"; out+=requestId;
  out+=",\"capture\":"; out+=quoted(captureState);
  out+=",\"photoEvents\":"; out+=objects;
  out+=",\"lastPtpError\":"; out+=lastError;
  out+="}";
  reply(200,out);
}
void settingsApi() {
  if (!online || gone) return errorReply(503,"offline");
  String out;
  if (!out.reserve(3600)) return errorReply(503,"memory");
  out=String("{\"writeSupported\":")+(canWrite && mode==3 ? "true":"false");
  for (auto &s:settings) {
    out+=","; out+=quoted(s.name); out+=":{\"value\":";
    out+=quoted(label(s.prop,s.current));
    out+=",\"choices\":[";
    bool first=true;
    for (size_t i=0;i<s.count;i++) {
      const char *v=label(s.prop,s.choices[i]);
      if (!v) continue;
      if (!first) out+=",";
      out+=quoted(v); first=false;
    }
    out+="]}";
  }
  out+="}";
  reply(200,out);
}
bool ready() {
  if (api.header("X-OpenGate")!="1") { errorReply(403,"header"); return false; }
  if (!online || gone) { errorReply(503,"offline"); return false; }
  if (waiting) { errorReply(409,"pending"); return false; }
  if (!events()) { errorReply(503,"poll_failed"); return false; }
  return true;
}
void setApi() {
  if (!ready()) return;
  if (!canWrite || mode!=3) return errorReply(409,"manual_write_unavailable");
  if (api.args()!=1) return errorReply(400,"one_setting_required");
  for (auto &s:settings) {
    if (api.argName(0)!=s.name || s.current==UNKNOWN) continue;
    for (size_t i=0;i<s.count;i++) {
      uint16_t code=s.choices[i];
      const char *value=label(s.prop,code);
      if (!value || api.arg(0)!=value) continue;
      if (s.current!=code) {
        if (!command(SET,0,s.prop,code)) return errorReply(502,"write_failed");
        uint32_t start=millis();
        while (millis()-start<1200 && s.current!=code) {
          delay(50);
          if (!events()) break;
        }
        if (s.current!=code) return errorReply(502,"unconfirmed");
      }
      return reply(200,String("{\"setting\":")+quoted(s.name)+",\"value\":"+quoted(value)+"}");
    }
  }
  errorReply(422,"choose_reported_value");
}

void captureApi() {
  if (!ready()) return;
  if (api.args()) return errorReply(400,"no_arguments");
  if (auto reason=blockReason()) return errorReply(409,reason);
  requestId++;
  captureState="rejected";
  if (!command(PRESS,2,1,0)) return errorReply(502,"half_press_failed");
  delay(100);
  if (!events() || blockReason()) {
    command(RELEASE,1,1);
    return errorReply(502,"precheck_failed");
  }
  const bool full=command(PRESS,2,2,0);
  if (full || broken) captureState="unknown";
  bool released=false;
  if (full) {
    captureStarted=millis();
    waiting=true;
    captureState="pending";
    released=command(RELEASE,1,2);
    events();
  }
  bool halfReleased=command(RELEASE,1,1);
  if (!halfReleased || (full && !released)) {
    fault();
    return errorReply(502,"release_unconfirmed");
  }
  if (!full) return errorReply(502,"full_press_failed");
  reply(202,String("{\"requestId\":")+requestId+",\"accepted\":true}");
}

// OpenGate's saved profile, or the ESP32 station profile. Never print either.
void startNetwork() {
  struct Profile { char ssid[33], key[65]; } profile{};
  Preferences store;
  bool saved=false;
  if (store.begin("og-printer",true)) {
    saved=store.getBytesLength("network")==sizeof(profile) &&
          store.getBytes("network",&profile,sizeof(profile))==sizeof(profile) &&
          profile.ssid[0] && !profile.ssid[32] && !profile.key[64];
    store.end();
  }
  WiFi.persistent(!saved);
  WiFi.mode(WIFI_STA);
  WiFi.setAutoReconnect(true);
  if (saved) WiFi.begin(profile.ssid,profile.key);
  else WiFi.begin();
  volatile uint8_t *bytes=(volatile uint8_t*)&profile;
  for (size_t i=0;i<sizeof(profile);i++) bytes[i]=0;
}
bool startUsb() {
  usb_host_config_t cfg{};
  cfg.intr_flags=ESP_INTR_FLAG_LEVEL1;
  if (usb_host_install(&cfg)!=ESP_OK) return false;
  usb_host_client_config_t cc{};
  cc.max_num_event_msg=8;
  cc.async.client_event_callback=deviceEvent;
  if (usb_host_transfer_alloc(CHUNK,0,&transfer)!=ESP_OK ||
      usb_host_client_register(&cc,&client)!=ESP_OK) return false;
  if (xTaskCreate(hostTask,"usb_host",4096,nullptr,5,nullptr)!=pdPASS) return false;
  return true;
}
} // namespace

void setup() {
  Serial.begin(115200);
  startNetwork();
  api.collectHeaders(headers,1);
  api.on("/api/status",HTTP_GET,statusApi);
  api.on("/api/settings",HTTP_GET,settingsApi);
  api.on("/api/settings",HTTP_POST,setApi);
  api.on("/api/capture",HTTP_POST,captureApi);
  api.onNotFound([](){ errorReply(404,"route"); });
  if (!startUsb()) { state="host_error"; client=nullptr; }
}
void loop() {
  pump();
  if (WiFi.status()==WL_CONNECTED && uint32_t(WiFi.localIP())) {
    if (!serving) {
      api.begin();
      serving=true;
      Serial.print("EOS5D2 API http://");
      Serial.print(WiFi.localIP());
      Serial.println("/api/status");
    }
    api.handleClient();
  } else {
    if (serving) { api.stop(); serving=false; }
    if (millis()-lastWifi>=20000) {
      lastWifi=millis();
      WiFi.reconnect();
    }
  }
  delay(2);
}
