#include <Arduino.h>
#include "OptaBlue.h"
using namespace Opta;

void setup(){
  Serial.begin(115200);
  OptaController.begin();
}

void loop(){
  DigitalMechExpansion exp0 = OptaController.getExpansion(0);
  exp0.updateDigitalInputs();

  // Mirror each input to its matching output (I1→O1, … I8→O8)
  for (uint8_t ch=0; ch<8; ++ch){
    PinStatus s = exp0.digitalRead(ch);
    exp0.digitalWrite(ch, s); // HIGH→relay ON, LOW→relay OFF
  }

  delay(25);
}
