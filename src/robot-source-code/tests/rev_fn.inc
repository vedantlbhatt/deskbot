static uint8_t probe21() {             // 1 = follows the weak pulls (V1), 2 = held by something else (V2), 0 = unsteady
  uint8_t lo = 0, hi = 0;
  for (int i = 0; i < 3; i++) {
    pinMode(21, INPUT_PULLDOWN); delay(2); lo += digitalRead(21);
    pinMode(21, INPUT_PULLUP); delay(2); hi += digitalRead(21);
  }
  pinMode(21, INPUT);
  if (lo == 0 && hi == 3) return 1;
  if ((lo == 0 && hi == 0) || (lo == 3 && hi == 3)) return 2;
  return 0;
}
static void screenResets() {
  bool exp = false; for (int i = 0; i < 3 && !exp; i++) { exp = i2cAck(EXPANDER_ADDR); if (!exp) delay(10); }   // asked up to three times
  if (exp) expanderWrite(0x03, 0xFF);  // first of all: every expander pin an input, whatever an earlier program left it driving.
                                       // On V2 the 10 k pull-down now holds the screen in reset, so its sync output is quiet.
  bool touchUp = false;                // wait until the touch chip has answered once with nothing held: after power-on it needs a few hundred ms
  for (int i = 0; i < 100 && !touchUp; i++) { touchUp = i2cAck(0x38); if (!touchUp) delay(10); }
  uint8_t a = probe21(), b = 0;        // test A
  bool ackAfter = touchUp;
  if (exp && touchUp) {                // test B needs a touch chip that was answering
    expanderWrite(0x01, 0xFD);         // latch: pin 1 will be low once it is an output
    expanderWrite(0x03, 0xFD);         // pin 1 low
    delay(10);
    bool ackHeld = false; for (int i = 0; i < 3; i++) { if (i2cAck(0x38)) ackHeld = true; delay(3); }   // asked three times
    expanderWrite(0x03, 0xFF);         // let pin 1 go (its pull-up raises it)
    ackAfter = ackHeld;
    for (int i = 0; i < 100 && !ackAfter; i++) { delay(10); ackAfter = i2cAck(0x38); }   // out of reset it needs a few hundred ms again: wait up to 1 s
    b = ackHeld ? 1 : (ackAfter ? 2 : 0);
  }
  unitRev = (a && b && a != b) ? 0 : (b ? b : a);
  if (unitRev == 2 && !exp) unitRev = 0;   // a V2 without its expander cannot be started
  if (unitRev == 2) {                  // V2: release the screen's reset by driving expander pin 0 high and keeping it there
    expanderWrite(0x01, 0xFF);
    expanderWrite(0x03, 0xFE);
  } else if (unitRev == 1) {           // V1: reset pulse on GPIO21, then held high
    digitalWrite(21, LOW); pinMode(21, OUTPUT); delay(20); digitalWrite(21, HIGH);
  } else {
    pinMode(21, INPUT_PULLUP);         // unknown: only the weak pull-up, so a V1 reset line does not float and a V2 sync output is not fought
  }
  delay(120);
  if (!ackAfter) touchAddr = 0;        // no touch chip answering: do not poll it
}
