#include <Peripheral.h>
using namespace Peripheral;
Characteristic *command;
uint32_t nextRead;
bool connectStation() {
  command = find("a6ed0401-d344-460a-8075-b9e8ec90d71b", "a6ed0404-d344-460a-8075-b9e8ec90d71b");
  nextRead = millis() + 1000;
  return command &&
         subscribe(find("0000f5a0-0000-1000-8000-00805f9b34fb", "0000f5a1-0000-1000-8000-00805f9b34fb"));
}
void zones(Characteristic *, const uint8_t *p, size_t n) {
  if (n < 54 || p[0] != 'M' || p[1] != 'E')
    return;
  String temps;
  for (int i : {11, 16, 18, 20, 22}) {
    if (temps.length())
      temps += ',';
    unsigned t = le(p + i);
    temps += t < 0xa000 ? String(t / 100., 2) : String("null");
  }
  report(R"({"zones_C":[%s],"ambient_C":%s,"station_percent":%s,"probe_percent":%s})", temps.c_str(),
         p[13] && p[13] < 250 ? String(p[13]).c_str() : "null", p[8] <= 100 ? String(p[8]).c_str() : "null",
         p[15] <= 100 ? String(p[15]).c_str() : "null");
}
void setup() {
  start(R"HTML(<div id=zones style="display:grid;grid-template-columns:repeat(3,1fr);gap:8px"></div>
 <script>
 window.render=s=>{
 const box=$("zones");box.replaceChildren();
 if(s.state!="connected"||s.age_s>10||!s.last.zones_C){box.textContent="Waiting for probe";return}
 for(const [i,t] of [...s.last.zones_C,s.last.ambient_C].entries()){
 const cell=document.createElement("div"),value=document.createElement("strong");
 cell.style="padding:10px 6px;border-radius:10px;background:#edf5f4";
 value.style="display:block;font-size:1.15em";
 value.textContent=t==null?"—":t.toFixed(1)+" °C";
 cell.append(i==5?"Ambient":"Zone "+(i+1),value);box.append(cell)
 }}
 </script>)HTML");
}
void loop() {
  if (service(connectStation, zones) && due(nextRead)) {
    send(command, {1, 6, 2});
    nextRead = millis() + 3000;
  }
}
