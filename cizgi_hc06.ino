/*
  QTRSensors 4.0.0 ile çalışır. HC-06 (klasik Bluetooth): HC-06 TX -> D0, HC-06 RX -> D1
  (D1'den HC-06 RX'e gerilim bölücü kullanın: 1k seri, 2k GND'ye).
  KOD YÜKLERKEN modülün TX/RX kablolarını çıkarın!
*/
#include <QTRSensors.h>
#include <EEPROM.h>

QTRSensors qtr;
const uint8_t SensorCount = 8;
uint16_t sensorValues[SensorCount];

// SAĞ MOTOR
#define sagmotor2 6
#define sagmotor1 7
#define sagmotorpwmpin 5
// SOL MOTOR
#define solmotor2 9
#define solmotor1 8
#define solmotorpwmpin 10
#define LED 13

float Kp = 0.1;
float Kd = 0.0;
int tabanhiz = 90;
int hata = 0, sonhata = 0;
int sagmotorpwm = 0, solmotorpwm = 0;
bool calis = false;             // telefondan B = başla, D = dur
unsigned long sonGonderim = 0;

struct Ayar { uint16_t imza; float kp; float kd; int hiz; };
const uint16_t IMZA = 0xC12A;
char komut[16];
uint8_t uzunluk = 0;

void ayarYukle() {
  Ayar a;
  EEPROM.get(0, a);
  if (a.imza == IMZA) { Kp = a.kp; Kd = a.kd; tabanhiz = a.hiz; }
}

void ayarKaydet() {
  Ayar a = {IMZA, Kp, Kd, tabanhiz};
  EEPROM.put(0, a);
}

// Komutlar (her biri satır sonu ile): B, D, K, P<kp>, I<kd>, V<hiz>
void komutIsle() {
  float deger = atof(komut + 1);
  switch (komut[0]) {
    case 'B': calis = true; break;
    case 'D': calis = false; break;
    case 'K': ayarKaydet(); break;
    case 'P': Kp = max(deger, 0.0f); break;
    case 'I': Kd = max(deger, 0.0f); break;
    case 'V': tabanhiz = constrain((int)deger, 0, 254); break;
  }
}

void komutOku() {
  while (Serial.available()) {
    char c = Serial.read();
    if (c == '\n') { komut[uzunluk] = 0; komutIsle(); uzunluk = 0; }
    else if (c != '\r' && uzunluk < sizeof(komut) - 1) komut[uzunluk++] = c;
  }
}

void sensoroku() {
  uint16_t position = qtr.readLineWhite(sensorValues);
  hata = (int)position - 3500;
}

void pid() {
  int duzeltme = (int)(Kp * hata) + (int)(Kd * (hata - sonhata));
  sagmotorpwm = constrain(tabanhiz + duzeltme, -254, 254);
  solmotorpwm = constrain(tabanhiz - duzeltme, -254, 254);
  sonhata = hata;
}

void motor(int in1, int in2, int pwmPin, int hiz) {
  digitalWrite(in2, hiz > 0 ? HIGH : LOW);
  digitalWrite(in1, hiz > 0 ? LOW : HIGH);
  analogWrite(pwmPin, constrain(abs(hiz), 0, 254));
}

void motorkontrol(int sol, int sag) {
  motor(solmotor1, solmotor2, solmotorpwmpin, sol);
  motor(sagmotor1, sagmotor2, sagmotorpwmpin, sag);
}

// Format: S,ham0..ham7,hata,solpwm,sagpwm,calis,kp,kd,hiz
void gonder() {
  uint16_t ham[SensorCount];
  qtr.read(ham);                // ham değer: arızalı sensör belli olur
  Serial.print('S');
  for (uint8_t i = 0; i < SensorCount; i++) { Serial.print(','); Serial.print(ham[i]); }
  Serial.print(','); Serial.print(hata);
  Serial.print(','); Serial.print(calis ? solmotorpwm : 0);
  Serial.print(','); Serial.print(calis ? sagmotorpwm : 0);
  Serial.print(','); Serial.print(calis ? 1 : 0);
  Serial.print(','); Serial.print(Kp, 3);
  Serial.print(','); Serial.print(Kd, 3);
  Serial.print(','); Serial.println(tabanhiz);
}

void setup() {
  Serial.begin(9600);           // HC-06 varsayılan hızı
  ayarYukle();
  qtr.setTypeAnalog();
  qtr.setSensorPins((const uint8_t[]){A0, A1, A2, A3, A4, A5, A6, A7}, SensorCount);

  const uint8_t cikislar[] = {sagmotor1, sagmotor2, sagmotorpwmpin,
                              solmotor1, solmotor2, solmotorpwmpin, LED};
  for (uint8_t p : cikislar) pinMode(p, OUTPUT);

  delay(500);
  digitalWrite(LED, HIGH);
  for (uint16_t i = 0; i < 150; i++) { qtr.calibrate(); delay(20); }
  digitalWrite(LED, LOW);
  delay(1000);
}

void loop() {
  komutOku();
  sensoroku();
  pid();
  if (calis) motorkontrol(solmotorpwm, sagmotorpwm);
  else motorkontrol(0, 0);

  if (millis() - sonGonderim >= 250) {
    sonGonderim = millis();
    gonder();
  }
}
