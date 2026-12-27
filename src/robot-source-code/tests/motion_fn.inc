struct Axis {
  int pin; int ch; float limit; float pos; float vel; float target;
  int trimUs; bool inverted; bool driving; uint32_t arrivedAt;
  float avgDt; bool restarted; float usedDt;   // usual step period; last step restarted from rest; step length the last step used
};
Axis pan = {PIN_PAN, 0, PAN_LIMIT_DEG, 0, 0, 0, 0, false, false, 0, 0, false, 0};
Axis nod = {PIN_NOD, 1, NOD_LIMIT_DEG, 0, 0, 0, 0, false, false, 0, 0, false, 0};
static const int PWM_BITS = 14, PWM_HZ = 50;

void pwmAttach(Axis &a) {
#if ESP_ARDUINO_VERSION_MAJOR >= 3
  ledcAttach(a.pin, PWM_HZ, PWM_BITS);
#else
  ledcSetup(a.ch, PWM_HZ, PWM_BITS);
  ledcAttachPin(a.pin, a.ch);
#endif
}
void pwmWriteUs(Axis &a, int us) {
  uint32_t duty = (uint32_t)((uint64_t)us * ((1u << PWM_BITS) - 1) / 20000u);
#if ESP_ARDUINO_VERSION_MAJOR >= 3
  ledcWrite(a.pin, duty);
#else
  ledcWrite(a.ch, duty);
#endif
}
int angleToUs(const Axis &a, float deg) {
  float d = a.inverted ? -deg : deg;
  float mid = (SERVO_MIN_US + SERVO_MAX_US) / 2.0f + a.trimUs;
  float usPerDeg = (SERVO_MAX_US - SERVO_MIN_US) / 180.0f;
  return constrain((int)lroundf(mid + d * usPerDeg), SERVO_MIN_US, SERVO_MAX_US);
}
void setTarget(Axis &a, float deg) { if (!isfinite(deg)) return;   // "nan" or "inf" from a web request would otherwise run the servo to its end stop
  bool n = (&a == &nod); a.target = constrain(deg, n ? -NOD_LIMIT_DOWN_DEG : -a.limit, n ? NOD_LIMIT_UP_DEG : a.limit); }

// trapezoid-ish motion: accelerate toward target, brake in time, never exceed MAX_SPEED
void stepAxis(Axis &a, float dt, bool mayRelease) {
  if (!isfinite(a.pos) || !isfinite(a.vel) || !isfinite(a.target)) { if (!isfinite(a.target)) a.target = 0; a.pos = a.target; a.vel = 0; }
  if (!(dt > 0.0f)) dt = 0.0f;                       // also catches NaN
  // a hold-up (upload, WiFi reconnect) is a gap far longer than the loop's usual period: the servo has stopped at its last
  // pulse meanwhile, so start again from rest rather than at full speed. A loop that is merely slow keeps moving.
  bool holdUp = dt > 0.06f && dt > 2.0f * a.avgDt;   // e.g. one 70 ms gap in a 20 ms loop: the servo caught up and stopped; no 14-degree jump
  a.avgDt = a.avgDt > 0.0f ? a.avgDt + ((dt < 1.0f ? dt : 1.0f) - a.avgDt) * 0.2f : (dt < 1.0f ? dt : 1.0f);
  a.restarted = holdUp;
  if (holdUp) { dt = 0.02f; a.vel = 0; }
  if (dt > 0.1f) dt = 0.1f;                          // a steadily slow loop: at most a 0.1 s step (the 6-degree limit below then applies)
  a.usedDt = dt;
  float err = a.target - a.pos;
  if (fabsf(err) < 0.15f && fabsf(a.vel) < 4.0f && fabsf(a.vel) <= MAX_ACCEL_DPS2 * dt * 1.001f) {   // settle, if that stop is itself gentle
    a.pos = a.target; a.vel = 0;
    if (a.driving && a.arrivedAt == 0) a.arrivedAt = millis();
    if (a.driving && mayRelease && millis() - a.arrivedAt > IDLE_RELEASE_MS) {
      pwmWriteUs(a, 0);            // 0 duty = pin held low = servo relaxes, no hum
      a.driving = false;
    } else if (a.driving) {
      pwmWriteUs(a, angleToUs(a, a.pos));
    }
    return;
  }
  a.arrivedAt = 0;
  // speed limit for this step: top speed, but never more than MAX_JUMP_DEG of commanded angle in one step (a slow loop
  // otherwise makes the servo jerk from pulse to pulse)
  float A = MAX_ACCEL_DPS2, budget = A * dt;          // how much the speed may change in this step
  float vMax = MAX_SPEED_DPS;
  if (dt > 0.0f && MAX_JUMP_DEG / dt < vMax) vMax = MAX_JUMP_DEG / dt;
  if (fabsf(a.vel) > vMax) {
    float drop = fabsf(a.vel) - vMax;
    if (drop > budget) { a.vel = 0; a.restarted = true; }   // a step this long: the servo could not keep up and has stopped
    else { a.vel = a.vel > 0 ? vMax : -vMax; budget -= drop; }   // at its last pulse, so go on from rest as after a hold-up
  }
  float v0 = a.vel + (a.vel > 0 ? 1.0f : -1.0f) * (A * dt - budget);   // speed at the start of the step, before any capping
  float dir = err >= 0 ? 1.0f : -1.0f;
  // the fastest speed from which the head can still stop exactly on the target, counting the distance covered during this step
  float vStop = -A * dt + sqrtf(A * A * dt * dt + 2.0f * A * fabsf(err));
  float want = dir * (vStop < vMax ? vStop : vMax);
  a.vel += constrain(want - a.vel, -budget, budget);
  a.vel = constrain(a.vel, -vMax, vMax);
  a.pos += a.vel * dt;
  // reached it while moving toward it: stop on it only if that stop is gentle (a new target can land just ahead of a moving
  // head); otherwise carry on braking, pass it a little and come back. That little is always inside the limits: the head
  // was already slow enough to stop before its previous target, which was inside them.
  if ((a.target - a.pos) * dir <= 0 && a.vel * dir >= 0 && fabsf(v0) <= A * dt * 1.001f) { a.pos = a.target; a.vel = 0; }
  a.driving = true;
  pwmWriteUs(a, angleToUs(a, a.pos));
}

void setInverted(Axis &a, bool v) { a.inverted = v; a.pos = -a.pos; a.vel = -a.vel; a.driving = true; a.arrivedAt = 0; }   // same pulse, new meaning

// ---------------------------------------------------------------- gestures
struct Step { float pan, nod; uint16_t ms; };     // ms: pause after the head arrives, before the next step
const Step G_YES[]   = {{NAN, 15, 0}, {NAN, -10, 0}, {NAN, 15, 0}, {NAN, -10, 0}, {NAN, 0, 0}};
const Step G_NO[]    = {{22, NAN, 0}, {-22, NAN, 0}, {22, NAN, 0}, {-22, NAN, 0}, {0, NAN, 0}};
const Step G_HELLO[] = {{0, 20, 150}, {25, 10, 60}, {-25, 10, 60}, {0, 0, 0}};
const Step G_LOVE[]  = {{0, 15, 100}, {12, 15, 0}, {-12, 15, 0}, {12, 15, 0}, {-12, 15, 0}, {0, 0, 0}};
const Step *gSteps = nullptr; int gCount = 0, gIndex = 0; uint32_t gNextAt = 0, gStepAt = 0; bool gWaitArrive = false;
float gBasePan = 0, gBaseNod = 0;
#define PLAY(g) startGesture(g, sizeof(g) / sizeof(g[0]))
// gNextAt starts at now, not 0: after 24.9 days of uptime a signed compare with 0 would wait 24.8 days more
void startGesture(const Step *s, int n) { gSteps = s; gCount = n; gIndex = 0; gNextAt = millis(); gWaitArrive = false; gBasePan = pan.target; gBaseNod = nod.target; }
bool atTarget(const Axis &a) { return a.pos == a.target && a.vel == 0; }
void runGesture() {
  if (!gSteps) return;
  if (gWaitArrive) {                                 // wait for the last step's move to finish (at most 2 s, in case a hand holds the head)
    if (!(atTarget(pan) && atTarget(nod)) && millis() - gStepAt < 2000) return;
    gWaitArrive = false; gNextAt = millis() + gSteps[gIndex - 1].ms;
  }
  if ((int32_t)(millis() - gNextAt) < 0) return;
  if (gIndex >= gCount) { gSteps = nullptr; return; }
  const Step &s = gSteps[gIndex++];
  if (!isnan(s.pan)) setTarget(pan, s.pan);
  if (!isnan(s.nod)) setTarget(nod, s.nod);
  gStepAt = millis(); gWaitArrive = true;
}

