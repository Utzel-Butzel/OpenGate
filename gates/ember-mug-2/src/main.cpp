#include <Peripheral.h>
using namespace Peripheral;
Characteristic *temp, *battery, *goal;
uint32_t nextRead;
bool openMug() {
  const char *svc = "fc543622-236c-4c94-8fa9-944a3e5353fa";
  temp = find(svc, "fc540002-236c-4c94-8fa9-944a3e5353fa");
  goal = find(svc, "fc540003-236c-4c94-8fa9-944a3e5353fa");
  battery = find(svc, "fc540007-236c-4c94-8fa9-944a3e5353fa");
  nextRead = millis();
  return temp && goal && battery && temp->canRead() && goal->canRead() && battery->canRead();
}
void setup() {
  start(R"HTML(<h1 id=now>Waiting for mug</h1><meter min=0 max=100 id=batt></meter>
 <script>window.render=s=>{let v=s.last;$('now').textContent=s.state=='connected'&&s.sequence&&s.age_s<16?v.celsius+' °C · '+(v.ready?'Ready to drink':v.target_C?'Target '+v.target_C+' °C':'Heater off'):'Waiting for mug';$('batt').value=v.battery||0}</script>)HTML");
}
void loop() {
  if (!service(openMug) || !due(nextRead))
    return;
  nextRead = millis() + 5000;
  auto t = temp->readValue(), g = goal->readValue(), b = battery->readValue();
  if (t.size() < 2 || g.size() < 2 || b.empty() || uint8_t(b[0]) > 100)
    return;
  int c = le((const uint8_t *)t.data()), ref = le((const uint8_t *)g.data());
  if (c > 10500 || ref > 10000)
    return;
  report(R"({"celsius":%.2f,"target_C":%.2f,"battery":%u,"ready":%s})", c / 100., ref / 100., uint8_t(b[0]),
         ref && abs(c - ref) <= 100 ? "true" : "false");
}
