#include "Nmea.h"
#include "CdcPort.h"
#include <cassert>
#include <cmath>
#include <cstdio>
#include <string>
#include <vector>

std::string sentence(const std::string &body) {
  unsigned char sum = 0;
  for (char c : body) sum ^= c;
  char tail[6];
  snprintf(tail, sizeof(tail), "*%02X\r\n", sum);
  return "$" + body + tail;
}

void nmea() {
  Nmea::Stream stream;
  Nmea::Fix fix;
  auto send = [&](const std::string &bytes) {
    unsigned messages = 0;
    for (unsigned char c : bytes) if (stream.feed(c, fix)) ++messages;
    return messages;
  };
  // Independently checksummed, widely used NMEA examples.
  const std::string gga = "$GPGGA,123519,4807.038,N,01131.000,E,1,08,0.9,545.4,M,46.9,M,,*47\r\n";
  const std::string rmc = "$GPRMC,123519,A,4807.038,N,01131.000,E,022.4,084.4,230394,003.1,W*6A\r\n";
  for (size_t split=0; split<=gga.size(); ++split) {
    int count = send(gga.substr(0,split));
    count += send(gga.substr(split));
    assert(count==1 && fix.valid && !strcmp(fix.utc,"12:35:19"));
    assert(std::fabs(fix.latitude-48.1173)<1e-8 && std::fabs(fix.longitude-11.5166666667)<1e-8);
  }
  assert(send(gga+rmc)==2 && fix.valid);
  assert(send(sentence("GNRMC,003059.1,A,0115.00,S,00230.00,W,0,,110726,,,D"))==1);
  assert(fix.valid && fix.latitude==-1.25 && fix.longitude==-2.5 && !strcmp(fix.utc,"00:30:59"));
  assert(send(sentence("GNRMC,003059.1,V,,,,,,,110726,,,N"))==1 && !fix.valid);
  assert(send(sentence("GNGGA,,,,,,0,00,99.99,,,,,,"))==1 && !fix.valid);
  assert(send(sentence("GPGGA,235960,9000.0,N,18000.0,E,4,12,1,1,M,0,M,,"))==1);
  assert(fix.valid && fix.latitude==90 && fix.longitude==180);
  for (const char *bad : {"9000.1","1200.-1","9060.00","","0000e0","-1200.00"}) {
    assert(send(sentence(std::string("GPGGA,123456,")+bad+",N,00000.00,E,1,10,1,3,M,0,M,,"))==0);
  }
  assert(send(sentence("GPGGA,240000,0000,N,00000,E,1,10,1,3,M,0,M,,"))==0);
  assert(send(sentence("GPRMC,120000,A,0000,N,00000,E,0,,010126,,,S"))==1 && !fix.valid);
  assert(send("$GPGGA,garbage*FF\n")==0 && send(sentence("GPGSV,1,1,00"))==0);
  assert(send("$"+std::string(200,'x')+"\n"+rmc)==1 && fix.valid);
  assert(send(gga.substr(0,16))==0);
  stream.reset();
  assert(send(gga.substr(16))==0 && send(rmc)==1);
  assert(!Nmea::fresh(-1,0) && Nmea::fresh(200,5000199) && !Nmea::fresh(200,5000200));
}

using Bytes = std::vector<uint8_t>;
void descriptors() {
  const Bytes acm{9,4,2,0,1,2,2,1,0}, data{9,4,3,0,2,10,0,0,0};
  const Bytes caps{4,0x24,2,2}, link{5,0x24,6,2,3}, call{5,0x24,1,0,3};
  const Bytes in{7,5,0x82,2,64,0,0}, out{7,5,0x01,2,64,0,0};
  auto discover = [](std::initializer_list<Bytes> descriptors) {
    Bytes config{9,2,0,0,2,1,0,0x80,50};
    for (const auto &d: descriptors) config.insert(config.end(),d.begin(),d.end());
    return Cdc::find(config.data(),config.size());
  };
  auto port = discover({acm,caps,link,data,out,in});
  assert(port.control==2 && port.data==3 && port.packet==64 && port.endpoint==0x82 && port.lineState);
  port = discover({data,in,out,acm,call});
  assert(port.endpoint==0x82 && !port.lineState);
  assert(!discover({acm,caps,data,in}).endpoint);
  assert(!discover({acm,link,in,data,out}).endpoint);
  assert(!discover({acm,link,data,{7,5,0x81,3,8,0,1}}).endpoint);
  assert(!discover({acm,{0,0},data,in}).endpoint);
  assert(!discover({acm,link,data,{7,5}}).endpoint);
  assert(!discover({{9,4,0,0,1,0xff,0xff,0,0},in}).endpoint);
}
int main() { nmea(); descriptors(); }
