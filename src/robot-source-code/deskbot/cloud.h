// The way to the robot from anywhere: it keeps asking a small private website (src/deskbot-cloud) "anything for me?" over an encrypted
// connection it opens itself, and hands each request to its own web page server, so the phone can do all that the robot's page can.
// Runs on the other processor core; without a network it just waits. The robot is known by a secret made on this chip; the 6-digit code
// that a phone needs once is only ever shown on the robot's own screen.
#pragma once
#include <WiFiClientSecure.h>
#define CLOUD_HOST "deskbot-production-007edd28.up.railway.app"
#define CLOUD_PAGE "saanjhh.org"   // shown to people; same website. The robot itself uses CLOUD_HOST, which cannot expire

namespace cloud {
static const char ROOTS[] PROGMEM = R"PEM(
-----BEGIN CERTIFICATE-----
MIIFazCCA1OgAwIBAgIRAIIQz7DSQONZRGPgu2OCiwAwDQYJKoZIhvcNAQELBQAw
TzELMAkGA1UEBhMCVVMxKTAnBgNVBAoTIEludGVybmV0IFNlY3VyaXR5IFJlc2Vh
cmNoIEdyb3VwMRUwEwYDVQQDEwxJU1JHIFJvb3QgWDEwHhcNMTUwNjA0MTEwNDM4
WhcNMzUwNjA0MTEwNDM4WjBPMQswCQYDVQQGEwJVUzEpMCcGA1UEChMgSW50ZXJu
ZXQgU2VjdXJpdHkgUmVzZWFyY2ggR3JvdXAxFTATBgNVBAMTDElTUkcgUm9vdCBY
MTCCAiIwDQYJKoZIhvcNAQEBBQADggIPADCCAgoCggIBAK3oJHP0FDfzm54rVygc
h77ct984kIxuPOZXoHj3dcKi/vVqbvYATyjb3miGbESTtrFj/RQSa78f0uoxmyF+
0TM8ukj13Xnfs7j/EvEhmkvBioZxaUpmZmyPfjxwv60pIgbz5MDmgK7iS4+3mX6U
A5/TR5d8mUgjU+g4rk8Kb4Mu0UlXjIB0ttov0DiNewNwIRt18jA8+o+u3dpjq+sW
T8KOEUt+zwvo/7V3LvSye0rgTBIlDHCNAymg4VMk7BPZ7hm/ELNKjD+Jo2FR3qyH
B5T0Y3HsLuJvW5iB4YlcNHlsdu87kGJ55tukmi8mxdAQ4Q7e2RCOFvu396j3x+UC
B5iPNgiV5+I3lg02dZ77DnKxHZu8A/lJBdiB3QW0KtZB6awBdpUKD9jf1b0SHzUv
KBds0pjBqAlkd25HN7rOrFleaJ1/ctaJxQZBKT5ZPt0m9STJEadao0xAH0ahmbWn
OlFuhjuefXKnEgV4We0+UXgVCwOPjdAvBbI+e0ocS3MFEvzG6uBQE3xDk3SzynTn
jh8BCNAw1FtxNrQHusEwMFxIt4I7mKZ9YIqioymCzLq9gwQbooMDQaHWBfEbwrbw
qHyGO0aoSCqI3Haadr8faqU9GY/rOPNk3sgrDQoo//fb4hVC1CLQJ13hef4Y53CI
rU7m2Ys6xt0nUW7/vGT1M0NPAgMBAAGjQjBAMA4GA1UdDwEB/wQEAwIBBjAPBgNV
HRMBAf8EBTADAQH/MB0GA1UdDgQWBBR5tFnme7bl5AFzgAiIyBpY9umbbjANBgkq
hkiG9w0BAQsFAAOCAgEAVR9YqbyyqFDQDLHYGmkgJykIrGF1XIpu+ILlaS/V9lZL
ubhzEFnTIZd+50xx+7LSYK05qAvqFyFWhfFQDlnrzuBZ6brJFe+GnY+EgPbk6ZGQ
3BebYhtF8GaV0nxvwuo77x/Py9auJ/GpsMiu/X1+mvoiBOv/2X/qkSsisRcOj/KK
NFtY2PwByVS5uCbMiogziUwthDyC3+6WVwW6LLv3xLfHTjuCvjHIInNzktHCgKQ5
ORAzI4JMPJ+GslWYHb4phowim57iaztXOoJwTdwJx4nLCgdNbOhdjsnvzqvHu7Ur
TkXWStAmzOVyyghqpZXjFaH3pO3JLF+l+/+sKAIuvtd7u+Nxe5AW0wdeRlN8NwdC
jNPElpzVmbUq4JUagEiuTDkHzsxHpFKVK7q4+63SM1N95R1NbdWhscdCb+ZAJzVc
oyi3B43njTOQ5yOf+1CceWxG1bQVs5ZufpsMljq4Ui0/1lvh+wjChP4kqKOJ2qxq
4RgqsahDYVvTH9w7jXbyLeiNdd8XM2w9U/t7y0Ff/9yi0GE44Za4rF2LN9d11TPA
mRGunUHBcnWEvgJBQl9nJEiU0Zsnvgc/ubhPgXRR4Xq37Z0j4r7g1SgEEzwxA57d
emyPxgcYxn/eR44/KJ4EBs+lVDR3veyJm+kXQ99b21/+jh5Xos1AnX5iItreGCc=
-----END CERTIFICATE-----
-----BEGIN CERTIFICATE-----
MIICGzCCAaGgAwIBAgIQQdKd0XLq7qeAwSxs6S+HUjAKBggqhkjOPQQDAzBPMQsw
CQYDVQQGEwJVUzEpMCcGA1UEChMgSW50ZXJuZXQgU2VjdXJpdHkgUmVzZWFyY2gg
R3JvdXAxFTATBgNVBAMTDElTUkcgUm9vdCBYMjAeFw0yMDA5MDQwMDAwMDBaFw00
MDA5MTcxNjAwMDBaME8xCzAJBgNVBAYTAlVTMSkwJwYDVQQKEyBJbnRlcm5ldCBT
ZWN1cml0eSBSZXNlYXJjaCBHcm91cDEVMBMGA1UEAxMMSVNSRyBSb290IFgyMHYw
EAYHKoZIzj0CAQYFK4EEACIDYgAEzZvVn4CDCuwJSvMWSj5cz3es3mcFDR0HttwW
+1qLFNvicWDEukWVEYmO6gbf9yoWHKS5xcUy4APgHoIYOIvXRdgKam7mAHf7AlF9
ItgKbppbd9/w+kHsOdx1ymgHDB/qo0IwQDAOBgNVHQ8BAf8EBAMCAQYwDwYDVR0T
AQH/BAUwAwEB/zAdBgNVHQ4EFgQUfEKWrt5LSDv6kviejM9ti6lyN5UwCgYIKoZI
zj0EAwMDaAAwZQIwe3lORlCEwkSHRhtFcP9Ymd70/aTSVaYgLXTWNLxBo1BfASdW
tL4ndQavEi51mI38AjEAi/V3bNTIZargCyzuFJ0nN6T5U6VR5CmD1/iQMVtCnwr1
/q4AaOeMSQ+2b1tbFfLn
-----END CERTIFICATE-----
-----BEGIN CERTIFICATE-----
MIIFVzCCAz+gAwIBAgINAgPlk28xsBNJiGuiFzANBgkqhkiG9w0BAQwFADBHMQsw
CQYDVQQGEwJVUzEiMCAGA1UEChMZR29vZ2xlIFRydXN0IFNlcnZpY2VzIExMQzEU
MBIGA1UEAxMLR1RTIFJvb3QgUjEwHhcNMTYwNjIyMDAwMDAwWhcNMzYwNjIyMDAw
MDAwWjBHMQswCQYDVQQGEwJVUzEiMCAGA1UEChMZR29vZ2xlIFRydXN0IFNlcnZp
Y2VzIExMQzEUMBIGA1UEAxMLR1RTIFJvb3QgUjEwggIiMA0GCSqGSIb3DQEBAQUA
A4ICDwAwggIKAoICAQC2EQKLHuOhd5s73L+UPreVp0A8of2C+X0yBoJx9vaMf/vo
27xqLpeXo4xL+Sv2sfnOhB2x+cWX3u+58qPpvBKJXqeqUqv4IyfLpLGcY9vXmX7w
Cl7raKb0xlpHDU0QM+NOsROjyBhsS+z8CZDfnWQpJSMHobTSPS5g4M/SCYe7zUjw
TcLCeoiKu7rPWRnWr4+wB7CeMfGCwcDfLqZtbBkOtdh+JhpFAz2weaSUKK0Pfybl
qAj+lug8aJRT7oM6iCsVlgmy4HqMLnXWnOunVmSPlk9orj2XwoSPwLxAwAtcvfaH
szVsrBhQf4TgTM2S0yDpM7xSma8ytSmzJSq0SPly4cpk9+aCEI3oncKKiPo4Zor8
Y/kB+Xj9e1x3+naH+uzfsQ55lVe0vSbv1gHR6xYKu44LtcXFilWr06zqkUspzBmk
MiVOKvFlRNACzqrOSbTqn3yDsEB750Orp2yjj32JgfpMpf/VjsPOS+C12LOORc92
wO1AK/1TD7Cn1TsNsYqiA94xrcx36m97PtbfkSIS5r762DL8EGMUUXLeXdYWk70p
aDPvOmbsB4om3xPXV2V4J95eSRQAogB/mqghtqmxlbCluQ0WEdrHbEg8QOB+DVrN
VjzRlwW5y0vtOUucxD/SVRNuJLDWcfr0wbrM7Rv1/oFB2ACYPTrIrnqYNxgFlQID
AQABo0IwQDAOBgNVHQ8BAf8EBAMCAYYwDwYDVR0TAQH/BAUwAwEB/zAdBgNVHQ4E
FgQU5K8rJnEaK0gnhS9SZizv8IkTcT4wDQYJKoZIhvcNAQEMBQADggIBAJ+qQibb
C5u+/x6Wki4+omVKapi6Ist9wTrYggoGxval3sBOh2Z5ofmmWJyq+bXmYOfg6LEe
QkEzCzc9zolwFcq1JKjPa7XSQCGYzyI0zzvFIoTgxQ6KfF2I5DUkzps+GlQebtuy
h6f88/qBVRRiClmpIgUxPoLW7ttXNLwzldMXG+gnoot7TiYaelpkttGsN/H9oPM4
7HLwEXWdyzRSjeZ2axfG34arJ45JK3VmgRAhpuo+9K4l/3wV3s6MJT/KYnAK9y8J
ZgfIPxz88NtFMN9iiMG1D53Dn0reWVlHxYciNuaCp+0KueIHoI17eko8cdLiA6Ef
MgfdG+RCzgwARWGAtQsgWSl4vflVy2PFPEz0tv/bal8xa5meLMFrUKTX5hgUvYU/
Z6tGn6D/Qqc6f1zLXbBwHSs09dR2CQzreExZBfMzQsNhFRAbd03OIozUhfJFfbdT
6u9AWpQKXCBfTkBdYiJ23//OYb2MI3jSNwLgjt7RETeJ9r/tSQdirpLsQBqvFAnZ
0E6yove+7u7Y/9waLd64NnHi/Hm3lCXRSHNboTXns5lndcEZOitHTtNCjv0xyBZm
2tIMPNuzjsmhDYAPexZ3FL//2wmUspO8IFgV6dtxQ/PeEMMA3KgqlbbC1j+Qa3bb
bP6MvPJwNQzcmRk13NfIRmPVNnGuV/u3gm3c
-----END CERTIFICATE-----
-----BEGIN CERTIFICATE-----
MIICCTCCAY6gAwIBAgINAgPlwGjvYxqccpBQUjAKBggqhkjOPQQDAzBHMQswCQYD
VQQGEwJVUzEiMCAGA1UEChMZR29vZ2xlIFRydXN0IFNlcnZpY2VzIExMQzEUMBIG
A1UEAxMLR1RTIFJvb3QgUjQwHhcNMTYwNjIyMDAwMDAwWhcNMzYwNjIyMDAwMDAw
WjBHMQswCQYDVQQGEwJVUzEiMCAGA1UEChMZR29vZ2xlIFRydXN0IFNlcnZpY2Vz
IExMQzEUMBIGA1UEAxMLR1RTIFJvb3QgUjQwdjAQBgcqhkjOPQIBBgUrgQQAIgNi
AATzdHOnaItgrkO4NcWBMHtLSZ37wWHO5t5GvWvVYRg1rkDdc/eJkTBa6zzuhXyi
QHY7qca4R9gq55KRanPpsXI5nymfopjTX15YhmUPoYRlBtHci8nHc8iMai/lxKvR
HYqjQjBAMA4GA1UdDwEB/wQEAwIBhjAPBgNVHRMBAf8EBTADAQH/MB0GA1UdDgQW
BBSATNbrdP9JNqPV2Py1PsVq8JQdjDAKBggqhkjOPQQDAwNpADBmAjEA6ED/g94D
9J+uHXqnLrmvT/aDHQ4thQEd0dlq7A/Cr8deVl5c1RxYIigL9zC2L7F8AjEA8GE8
p/SgguMh1YQdc4acLa/KNJvxn7kjNuK8YAOdgLOaVsjh4rsUecrNIdSUtUlD
-----END CERTIFICATE-----
)PEM";
static const uint32_t CODE_MS = 5 * 60000UL;
char secret[65] = "", code[7] = ""; uint32_t codeAt = 0;
volatile bool online = false, hurry = false, renew = false, pairedNow = false, *pageUp = nullptr;
uint32_t jobs = 0, connectMs = 0; int lastError = 0;

static void newSecret() {              // the radio is on by now, so the chip's random numbers are truly random
  for (int i = 0; i < 8; i++) snprintf(secret + i * 8, 9, "%08lx", (unsigned long)esp_random());
  prefs.putString("cloudKey", secret);
}
void showCode() { snprintf(code, sizeof code, "%06lu", (unsigned long)(esp_random() % 1000000)); codeAt = millis(); pairedNow = false; hurry = true; }   // called from the main loop
void hideCode() { code[0] = 0; }

struct Reply { int status = 0; long len = 0; String id, method, path, type; bool paired = false; };
static bool readHead(WiFiClient &c, Reply &r, uint32_t wait, bool breakable) {
  uint32_t t0 = millis(); String line; bool first = true; int total = 0;
  for (;;) {
    int ch = c.available() ? c.read() : -1;
    if (ch < 0) {
      if (!c.connected() || millis() - t0 > wait || (breakable && first && !line.length() && hurry)) return false;
      vTaskDelay(pdMS_TO_TICKS(10)); continue;
    }
    if (++total > 6000) return false;
    if (ch != '\n') { if (ch != '\r') line += (char)ch; continue; }
    if (!line.length()) return !first;
    if (first) { r.status = line.substring(9, 12).toInt(); first = false; }
    else {
      int k = line.indexOf(':'); String n = line.substring(0, k), v = line.substring(k + 1); n.toLowerCase(); v.trim();
      if (n == "content-length") r.len = v.toInt(); else if (n == "x-id") r.id = v; else if (n == "x-method") r.method = v;
      else if (n == "x-path") r.path = v; else if (n == "content-type") r.type = v; else if (n == "x-paired") r.paired = true;
    }
    line = "";
  }
}
static int readSome(WiFiClient &c, uint8_t *b, size_t n, uint32_t wait) {
  uint32_t t0 = millis();
  while (!c.available()) { if (!c.connected() || millis() - t0 > wait) return 0; vTaskDelay(1); }
  int k = c.read(b, n); return k > 0 ? k : 0;
}
// Passes one request to the robot's own page server and collects its answer. false = the line to the website broke.
static bool doJob(WiFiClientSecure &net, const Reply &job, int &status, String &out) {
  static uint8_t buf[1024]; status = 502; out = "{\"error\":\"The robot is busy\"}";
  WiFiClient me; bool ok = pageUp && *pageUp && me.connect(IPAddress(127, 0, 0, 1), 80, 3000);
  if (ok) ok = me.print(job.method + " " + job.path + " HTTP/1.1\r\nHost: localhost\r\nContent-Type: " + job.type + "\r\nContent-Length: " + String(job.len) + "\r\nConnection: close\r\n\r\n") > 0;
  for (long left = job.len; left > 0;) {              // read all of it in any case, so the next request starts in the right place
    int k = readSome(net, buf, left < (long)sizeof buf ? left : sizeof buf, 15000); if (!k) { me.stop(); return false; }
    if (ok && me.write(buf, k) != (size_t)k) ok = false;
    left -= k;
  }
  Reply a;
  if (ok && readHead(me, a, 15000, false) && a.len <= 20000) {
    String s; s.reserve(a.len + 1);
    while ((long)s.length() < a.len) { int k = readSome(me, buf, min((long)sizeof buf, a.len - (long)s.length()), 5000); if (!k) break; s.concat((const char *)buf, k); }
    if ((long)s.length() == a.len) { status = a.status; out = s; }
  }
  me.stop(); jobs++; return true;
}
void task(void *) {
  static WiFiClientSecure net; net.setCACert(ROOTS); net.setHandshakeTimeout(45);
  uint32_t wait = 5000, brokeAt = 0; bool first = true;
  String s = prefs.getString("cloudKey", ""); if (s.length() == 64) strcpy(secret, s.c_str());
  for (;;) {
    vTaskDelay(pdMS_TO_TICKS(50));
    if (code[0] && millis() - codeAt > CODE_MS) hideCode();
    if (WiFi.status() != WL_CONNECTED) { online = false; if (net.connected()) net.stop(); continue; }
    if (!secret[0] || renew) { newSecret(); renew = false; net.stop(); }
    if (!net.connected()) {
      online = false;
      if (!first && millis() - brokeAt < wait && !hurry) continue;
      first = false; net.stop();
      uint32_t c0 = millis(); bool up = net.connect(CLOUD_HOST, 443, 15000); connectMs = millis() - c0;
      if (!up) { char e[8]; lastError = net.lastError(e, sizeof e); brokeAt = millis(); wait = min(wait * 2, (uint32_t)60000); hurry = false; continue; }
      net.setNoDelay(true);
    }
    hurry = false;
    String head = String(" HTTP/1.1\r\nHost: " CLOUD_HOST "\r\nAuthorization: Bearer ") + secret + "\r\n";
    net.print("POST /r/poll" + head + "X-Code: " + code + "\r\nContent-Length: 0\r\n\r\n");
    if (net.connected()) online = true;
    Reply job;
    if (!readHead(net, job, 40000, true)) { net.stop(); brokeAt = millis(); if (!hurry) wait = 5000; else first = true; continue; }
    if (job.status == 204) { online = true; wait = 5000; if (job.paired) { pairedNow = true; hideCode(); } continue; }
    if (job.status != 200 || !job.id.length()) { lastError = job.status; net.stop(); brokeAt = millis(); wait = min(wait * 2, (uint32_t)60000); continue; }
    online = true; wait = 5000; int status; String out;
    if (!doJob(net, job, status, out)) { net.stop(); brokeAt = millis(); continue; }
    net.print("POST /r/reply" + head + "X-Id: " + job.id + "\r\nX-Status: " + String(status) + "\r\nContent-Type: application/json\r\nContent-Length: " + String(out.length()) + "\r\n\r\n" + out);
    Reply done; if (!readHead(net, done, 15000, false)) { net.stop(); brokeAt = millis(); }
  }
}
}  // namespace cloud
