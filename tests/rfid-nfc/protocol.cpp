#include "ReaderProtocol.h"
#include "KeyboardScan.h"
#include <cassert>
#include <string>
#include <vector>

using namespace Reader;
using Bytes = std::vector<uint8_t>;

void interfaces() {
  const Bytes ccid{9,4,0,0,3,11,0,0,0};
  const Bytes sam{9,4,1,0,2,11,0,0,0};
  const Bytes in{7,5,0x82,2,64,0,0}, out{7,5,3,2,64,0,0};
  const Bytes hid{9,4,2,0,1,3,1,1,0}, interrupt{7,5,0x81,3,8,0,4};
  Bytes cls(54);
  cls[0]=54; cls[1]=0x21; cls[40]=0xba; cls[41]=4; cls[42]=4; cls[44]=10; cls[45]=2;
  auto find=[](std::initializer_list<Bytes> descriptors) {
    Bytes config{9,2,0,0,1,1,0,0x80,50};
    for (auto &d: descriptors) config.insert(config.end(), d.begin(), d.end());
    return discover(config.data(), config.size());
  };
  auto found=find({ccid,cls,in,interrupt,out,sam,cls,out,in});
  assert(found.mode==Mode::Ccid && found.number==0 && found.in==0x82 && found.out==3);
  assert(find({ccid,cls,in,sam,cls,out}).mode==Mode::None);
  cls[42]=2;
  assert(find({ccid,cls,out,in}).mode==Mode::Ccid);
  cls[42]=1; // TPDU
  assert(find({ccid,cls,in,out}).mode==Mode::None);
  found=find({ccid,cls,in,out,hid,interrupt});
  assert(found.mode==Mode::Keyboard && found.packet==8 && found.number==2);
  assert(find({hid,{7,5}}).mode==Mode::None);
  assert(find({hid,{0,0}}).mode==Mode::None);
}
void transactions() {
  uint8_t cmd[15];
  assert(encode(cmd,Command::Status,7)==10 && cmd[0]==0x65 && cmd[6]==7);
  assert(encode(cmd,Command::PowerOn,8)==10 && cmd[0]==0x62 && cmd[7]==0);
  assert(encode(cmd,Command::Uid,9)==15);
  const uint8_t expected[]{0x6f,5,0,0,0,0,9,0,0,0,0xff,0xca,0,0,0};
  assert(!memcmp(cmd,expected,sizeof(expected)));
  char id[33]{};
  Bytes p{0x81,0,0,0,0,0,7,2,0,0};
  auto reply=[&](Command c){return decode(c,7,p.data(),p.size(),id);};
  assert(reply(Command::Status)==Reply::Absent);
  p[7]=1;
  assert(reply(Command::Status)==Reply::NeedsPower);
  p[7]=0;
  assert(reply(Command::Status)==Reply::Active);
  p={0x80,2,0,0,0,0,7,0,0,0,0x3b,0};
  assert(reply(Command::PowerOn)==Reply::Active);
  p={0x80,0,0,0,0,0,7,0x80,1,0};
  assert(reply(Command::Uid)==Reply::MoreTime);
  p={0x80,6,0,0,0,0,7,0,0,0,0,10,0x40,0xff,0x90,0};
  assert(reply(Command::Uid)==Reply::Uid && std::string(id)=="000A40FF");
  Presentation seen;
  assert(seen.changed(id) && !seen.changed(id));
  seen.removed();
  assert(seen.changed(id));
  p[10]=0x11;
  assert(reply(Command::Uid)==Reply::Uid && seen.changed(id));
  p.back()=1;
  assert(reply(Command::Uid)==Reply::Failed);
  p.back()=0; p[9]=1;
  assert(reply(Command::Uid)==Reply::Failed);
  p[9]=0; p[7]=0x40;
  assert(reply(Command::Uid)==Reply::Failed);
  p[7]=0; p[6]++;
  assert(reply(Command::Uid)==Reply::Malformed);
  p[6]--; p[5]=1;
  assert(reply(Command::Uid)==Reply::Malformed);
  p[5]=0; p[4]=1;
  assert(reply(Command::Uid)==Reply::Malformed);
  p.resize(7);
  assert(reply(Command::Uid)==Reply::Malformed);
}
std::vector<std::string> scans;
int rejects;
void complete(const char *id) {
  if (validKeyboardId(id)) scans.emplace_back(id);
  else ++rejects;
}
void reject() { ++rejects; }
void keyboard() {
  KeyboardScan::Decoder k;
  auto send=[&](const std::string &text) {
    for(char c:text) {
      auto stroke=KeyboardScan::stroke(c);
      uint8_t keys[8]{stroke.modifier,0,stroke.key}, released[8]{};
      k.report(keys,complete,reject);
      k.report(released,complete,reject);
    }
  };
  send("001A-b:7\n001A-b:7\n");
  assert(scans.size()==2 && scans[0]=="001A-b:7" && scans[0]==scans[1]);
  send("discard"); k.reset(); send("0F\n");
  assert(scans.back()=="0F");
  send("bad space\n"); send(std::string(129,'0')+"\n");
  uint8_t ctrlA[8]{1,0,4};
  k.report(ctrlA,complete,reject); send("9\n");
  assert(rejects==3 && scans.size()==3);
}
int main() { interfaces(); transactions(); keyboard(); }
