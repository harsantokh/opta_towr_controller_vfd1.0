#include <Arduino.h>
#include <SPI.h>
#include <Ethernet.h>
#include "OptaBlue.h"        // Arduino OPTA + expansions API
using namespace Opta;

#include "Config.h"
#include "IOMap.h"
#include "WebUI.h"

// ====== Types ======
struct Tower {
  Chan reed;  // expansion/channel for reed input
  Chan out;   // expansion/channel for contactor relay

  PinStatus lastReed = LOW;   // will be set in setup() after first input scan
  unsigned long lastEdgeMs = 0;
  unsigned long lastChangeMs = 0;   // debounce timer

  float speed = PRESETS[0].speed;   // user-facing only
  unsigned long interval_ms = PRESETS[0].interval_ms;

  bool contactorOn = false;
  bool fault = false;
  unsigned long inhibitUntilMs = 0; // grace window after changes
};

static Tower towers[NUM_TOWERS];
static const char* FW_VERSION = "0.1-exp";

// ====== Ethernet ======
EthernetServer server(80);

// ====== Helpers ======
static inline void setRelayChan(const Chan& c, bool on){
  DigitalMechExpansion exp = OptaController.getExpansion(c.exp);
  exp.digitalWrite(c.ch, (RELAY_ACTIVE_HIGH ? (on?HIGH:LOW) : (on?LOW:HIGH)) );
}

void applyPresetToAll(uint8_t p){
  if (p > 2) return;
  for (uint8_t i=0;i<NUM_TOWERS;i++){
    towers[i].speed = PRESETS[p].speed;
    towers[i].interval_ms = PRESETS[p].interval_ms;
    towers[i].inhibitUntilMs = millis() + CHANGE_INHIBIT_MS; // atomic pair, then inhibit
  }
}

void ackFault(uint8_t t){
  if (t >= NUM_TOWERS) return;
  towers[t].fault = false;
}

void setContactor(uint8_t t, bool on){
  if (t >= NUM_TOWERS) return;
  if (towers[t].fault && on){
    // Disallow run while fault latched; require Ack first
    return;
  }
  towers[t].contactorOn = on;
  setRelayChan(towers[t].out, on);
  towers[t].inhibitUntilMs = millis() + CHANGE_INHIBIT_MS; // grace after start/stop
}

// ====== HTTP ======

void send200(EthernetClient &c, const char* mime){
  c.println("HTTP/1.1 200 OK");
  c.print("Content-Type: "); c.println(mime);
  c.println("Connection: close");
  c.println();
}

void handleState(EthernetClient &c){
  send200(c, "application/json");
  c.print('{');
  c.print("\"version\":\""); c.print(FW_VERSION); c.print("\",");
  c.print("\"towers\":[");
  unsigned long now = millis();
  for (uint8_t i=0;i<NUM_TOWERS;i++){
    if (i) c.print(',');
    unsigned long since = now - towers[i].lastEdgeMs;
    c.print('{');
    c.print("\"speed\":"); c.print(towers[i].speed,1); c.print(',');
    c.print("\"interval_ms\":"); c.print(towers[i].interval_ms); c.print(',');
    c.print("\"contactor_on\":"); c.print(towers[i].contactorOn?"true":"false"); c.print(',');
    c.print("\"fault\":"); c.print(towers[i].fault?"true":"false"); c.print(',');
    c.print("\"ms_since_edge\":"); c.print(since);
    c.print('}');
  }
  c.print(']');
  c.print('}');
}

int8_t getIntParam(const String& q, const char* key, long &out){
  String k = String(key) + "=";
  int idx = q.indexOf(k);
  if (idx < 0) return -1;
  int start = idx + k.length();
  int amp = q.indexOf('&', start);
  String v = (amp>=0) ? q.substring(start, amp) : q.substring(start);
  out = v.toInt();
  return 0;
}

int8_t getFloatParam(const String& q, const char* key, float &out){
  String k = String(key) + "=";
  int idx = q.indexOf(k);
  if (idx < 0) return -1;
  int start = idx + k.length();
  int amp = q.indexOf('&', start);
  String v = (amp>=0) ? q.substring(start, amp) : q.substring(start);
  out = v.toFloat();
  return 0;
}

void handleAPI(EthernetClient &c, const String &path, const String &query){
  if (path == "/api/state"){
    handleState(c);
    return;
  }
  else if (path == "/api/contactor"){
    long i=0,on=0; getIntParam(query, "i", i); getIntParam(query, "on", on);
    if (i>=0 && i<NUM_TOWERS) setContactor((uint8_t)i, on!=0);
    send200(c, "text/plain"); c.println("OK"); return;
  }
  else if (path == "/api/config"){
    long i=0; float sp=0; long itv=0;
    getIntParam(query, "i", i);
    getFloatParam(query, "speed", sp);
    getIntParam(query, "interval", itv);
    if (i>=0 && i<NUM_TOWERS && itv>0){
      towers[i].speed = sp;
      towers[i].interval_ms = (unsigned long)itv;
      towers[i].inhibitUntilMs = millis() + CHANGE_INHIBIT_MS; // atomic pair, then inhibit
    }
    send200(c, "text/plain"); c.println("OK"); return;
  }
  else if (path == "/api/preset"){
    long p=0; getIntParam(query, "p", p);
    if (p>=0 && p<3) applyPresetToAll((uint8_t)p);
    send200(c, "text/plain"); c.println("OK"); return;
  }
  else if (path == "/api/ack"){
    long t=0; getIntParam(query, "t", t);
    if (t>=0 && t<NUM_TOWERS) ackFault((uint8_t)t);
    send200(c, "text/plain"); c.println("OK"); return;
  }

  // default 404
  c.println("HTTP/1.1 404 Not Found");
  c.println("Connection: close");
  c.println();
}

void handleHTTP(){
  EthernetClient client = server.available();
  if (!client) return;

  String reqLine;
  String path="/", query="";
  unsigned long start = millis();
  while (client.connected() && (millis()-start)<1000){
    if (client.available()){
      char c = client.read();
      if (c=='\r') continue;
      if (c=='\n') break;
      reqLine += c;
    }
  }

  // Parse "GET /foo?x=1 HTTP/1.1"
  int sp1 = reqLine.indexOf(' ');
  int sp2 = reqLine.indexOf(' ', sp1+1);
  String url = (sp1>=0 && sp2>sp1) ? reqLine.substring(sp1+1, sp2) : "/";
  int q = url.indexOf('?');
  if (q>=0){ path = url.substring(0,q); query = url.substring(q+1); }
  else { path = url; }

  if (path == "/"){
    send200(client, "text/html; charset=utf-8");
    client.print(INDEX_HTML);
  } else if (path.startsWith("/api/")){
    handleAPI(client, path, query);
  } else {
    client.println("HTTP/1.1 404 Not Found");
    client.println("Connection: close");
    client.println();
  }

  delay(1);
  client.stop();
}

// ====== Core logic ======

inline bool readReedActive(uint8_t i, PinStatus &raw){
  DigitalMechExpansion exp = OptaController.getExpansion(REED_CH[i].exp);
  raw = exp.digitalRead(REED_CH[i].ch);
  return (REED_ACTIVE_HIGH ? (raw==HIGH) : (raw==LOW));
}

void readReedAndUpdate(uint8_t i){
  Tower &t = towers[i];
  PinStatus raw; bool act = readReedActive(i, raw);
  unsigned long now = millis();

  if (raw != t.lastReed){
    if (now - t.lastChangeMs >= REED_DEBOUNCE_MS){
      t.lastChangeMs = now;
      bool becameActive = (REED_ACTIVE_HIGH ? (raw==HIGH && t.lastReed==LOW) : (raw==LOW && t.lastReed==HIGH));
      t.lastReed = raw;
      if (becameActive){ t.lastEdgeMs = now; }
    }
  }

  // Fault logic: only when running, not in inhibit window
  if (t.contactorOn && !t.fault && now > t.inhibitUntilMs){
    unsigned long lateThresh = (unsigned long)(t.interval_ms * (1.0f + LATE_TOLERANCE));
    if ((now - t.lastEdgeMs) > lateThresh){
      t.fault = true;
      t.contactorOn = false;
      setRelayChan(t.out, false);
    }
  }
}

void setup(){
  Serial.begin(115200);
  delay(300);
  Serial.println();
  Serial.println("opta_tower_controller (OPTA + AFX00005) v0.1-exp");

  // Initialize OPTA controller and expansions
  OptaController.begin();

  // Initialize tower channel mapping
  for (uint8_t i=0;i<NUM_TOWERS;i++){
    towers[i].reed = REED_CH[i];
    towers[i].out  = OUT_CH[i];
    towers[i].lastEdgeMs = millis();
    towers[i].lastChangeMs = millis();
  }

  // First input scan to seed lastReed
  for (uint8_t e=0; e<NUM_EXPANSIONS; ++e){
    DigitalMechExpansion ex = OptaController.getExpansion(e);
    ex.updateDigitalInputs();
  }
  for (uint8_t i=0;i<NUM_TOWERS;i++){
    DigitalMechExpansion ex = OptaController.getExpansion(REED_CH[i].exp);
    towers[i].lastReed = ex.digitalRead(REED_CH[i].ch);
  }

  // Ensure outputs are off
  for (uint8_t i=0;i<NUM_TOWERS;i++) setRelayChan(towers[i].out, false);

  // Network (DHCP)
  Ethernet.init(10); // adjust CS if needed on OPTA
  if (Ethernet.begin(ETH_MAC) == 0){
    Serial.println("DHCP failed; using 192.168.1.222");
    IPAddress ip(192,168,1,222), dns(192,168,1,1), gw(192,168,1,1), mask(255,255,255,0);
    Ethernet.begin(ETH_MAC, ip, dns, gw, mask);
  }
  delay(200);
  Serial.print("IP: "); Serial.println(Ethernet.localIP());
  server.begin();
  Serial.println("HTTP server on :80");
}

void loop(){
  // Refresh inputs once per loop per expansion
  for (uint8_t e=0; e<NUM_EXPANSIONS; ++e){
    DigitalMechExpansion ex = OptaController.getExpansion(e);
    ex.updateDigitalInputs();
  }

  for (uint8_t i=0;i<NUM_TOWERS;i++) readReedAndUpdate(i);
  handleHTTP();
}
