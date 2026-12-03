// Smart Energy Meter, GEC Bharuch Advanced Microcontroller team project.
// Recovered from the project report. See README.md for build setup and scope.

#include <math.h>
#include <Wire.h>
#include <LiquidCrystal_I2C.h>
// I2C LCD address (change to 0x3F if your module is 0x3F)
LiquidCrystal_I2C lcd(0x27, 16, 2);
// --- Pins ---
const int ACS_PIN = A0;   // PA0 - ACS output after divider (20k top, 10k bottom)
const int ZMPT_PIN = A1;  // PA1 - ZMPT output (no divider assumed)
// --- ADC / sensor constants ---
const float Vref = 3.30f;     // STM32 reference voltage (3.3V)
const int ADC_MAX = 4095;     // 12-bit ADC
const float ACS_SENSITIVITY = 0.0087f; // V per Amp (adjust if using different ACS version)
// --- Divider (ACS) ---
// 20k top, 10k bottom => Vadc = Vsensor * (Rbottom/(Rtop+Rbottom)) = Vsensor * (10/(20+10)) = Vsensor * 1/3
// So scale back by 3.0
const float DIV_TOP = 20000.0f;
const float DIV_BOTTOM = 10000.0f;
const float ACS_DIV_SCALE = (DIV_TOP + DIV_BOTTOM) / DIV_BOTTOM; // = 3.0
// measurement config
const int CALIB_SAMPLES = 1500;
const unsigned long SAMPLE_WINDOW_US = 200000UL; // 200 ms
// offsets & scale (tune voltageScale to match multimeter for mains)
float acsOffsetV = 0.0f;    // sensor-side voltage midpoint (after scaling back)
float zmptOffsetV = 0.0f;   // measured zmpt midpoint (no divider)
float voltageScale = 3375.0f; // default, adjust with multimeter
// display timing
const unsigned long DISPLAY_INTERVAL_MS = 600;
unsigned long lastDisplayUpdate = 0;
// small settle/delay for ADC after switching channels (divider => ~10k source impedance)
const unsigned int ADC_SETTLE_US = 50; // 50 µs (increase if needed)
void setup() {
  Serial.begin(115200);
  analogReadResolution(12);  // Match the 0-4095 scale used below.
  lcd.init();
  lcd.backlight();
  lcd.clear();
  lcd.setCursor(0,0);
  lcd.print("Power Monitor");
  lcd.setCursor(0,1);
  lcd.print("Init...");
  delay(900);
  lcd.clear();
  // --- Calibration: read midpoints ---
  long sumI = 0, sumV = 0;
  for (int i = 0; i < CALIB_SAMPLES; ++i) {
    // ACS: dummy read + settle, then real read
    analogRead(ACS_PIN);
    delayMicroseconds(ADC_SETTLE_US);
    sumI += analogRead(ACS_PIN);
    // ZMPT: dummy read + settle, then real read
    analogRead(ZMPT_PIN);
    delayMicroseconds(ADC_SETTLE_US);
    sumV += analogRead(ZMPT_PIN);
    delayMicroseconds(20);
  }
  float avgI = sumI / (float)CALIB_SAMPLES;
  float avgV = sumV / (float)CALIB_SAMPLES;
  // Convert ADC -> measured voltage at ADC pin, then scale back to sensor voltage for ACS
  float v_adc_acs = (avgI / (float)ADC_MAX) * Vref;          // voltage seen by ADC (after divider)
  acsOffsetV = v_adc_acs * ACS_DIV_SCALE;                   // estimated ACS midpoint (sensor-side)
  zmptOffsetV = (avgV / (float)ADC_MAX) * Vref;             // zmpt midpoint (no divider)
  Serial.print("acsOffsetV (scaled back): "); Serial.println(acsOffsetV, 6);
  Serial.print("zmptOffsetV: "); Serial.println(zmptOffsetV, 6);
  lcd.setCursor(0,0);
  lcd.print("Calib OK        ");
  lcd.setCursor(0,1);
  lcd.print("Voff:");
  lcd.print(zmptOffsetV, 3);
  delay(1000);
  lcd.clear();
  lastDisplayUpdate = millis();
}
void loop() {
  // sampling window
  unsigned long start = micros();
  unsigned long now = start;
  unsigned long samples = 0;
  double sumSquaresI = 0.0;
  double sumSquaresVmod = 0.0;
  double sumVI = 0.0;
  while ((now - start) < SAMPLE_WINDOW_US) {
    // ACS read (allow settling due to divider)
    analogRead(ACS_PIN);
    delayMicroseconds(ADC_SETTLE_US);
    int rawI = analogRead(ACS_PIN);
    // ZMPT read
    analogRead(ZMPT_PIN);
    delayMicroseconds(ADC_SETTLE_US);
    int rawV = analogRead(ZMPT_PIN);
    // convert ADC -> voltages
    float v_adc_acs = (rawI / (float)ADC_MAX) * Vref;       // voltage at ADC pin (after divider)
    float vI_sensor = v_adc_acs * ACS_DIV_SCALE;           // scale back to ACS sensor output (sensor-side)
    float v_adc_zmpt = (rawV / (float)ADC_MAX) * Vref;     // ZMPT voltage at ADC pin (no divider)
    float vModCentered = v_adc_zmpt - zmptOffsetV;        // centered (ZMPT)
    float vActualInstant = vModCentered * voltageScale;   // scaled instantaneous voltage
    float vICentered = vI_sensor - acsOffsetV;            // centered sensor voltage (sensor-side)
    float iInst = vICentered / ACS_SENSITIVITY;          // instantaneous current (A)
    // accumulate
    sumSquaresI += (double)iInst * (double)iInst;
    sumSquaresVmod += (double)vModCentered * (double)vModCentered;
    sumVI += (double)vActualInstant * (double)iInst;
    samples++;
    delayMicroseconds(8); // small gap
    now = micros();
  }
  // compute RMS & real power
  double iRMS = 0.0, vRMSactual = 0.0, realPower = 0.0;
  if (samples > 0) {
    iRMS = sqrt(sumSquaresI / (double)samples);
    double vRMSmod = sqrt(sumSquaresVmod / (double)samples);
    vRMSactual = vRMSmod * voltageScale;
    realPower = (sumVI / (double)samples);
  }
  // serial
  Serial.print("V: "); Serial.print(vRMSactual, 2);
  Serial.print(" V  I: "); Serial.print(iRMS, 3);
  Serial.print(" A  P: "); Serial.print(realPower, 2);
  Serial.println(" W");
  // LCD update
  if (millis() - lastDisplayUpdate >= DISPLAY_INTERVAL_MS) {
    lastDisplayUpdate = millis();
    lcd.setCursor(0,0);
    lcd.print("V:");
    printFixedFloat(vRMSactual, 1, 6);
    lcd.print(" I:");
    printFixedFloat(iRMS, 2, 5);
    lcd.setCursor(0,1);
    lcd.print("P:");
    printFixedFloat(realPower, 1, 7);
    lcd.print("W   ");
  }
  delay(10);
}
// helper
void printFixedFloat(double val, int decimals, int fieldWidth) {
  char buf[24];
  dtostrf((float)val, 0, decimals, buf);
  String s = String(buf);
  while (s.length() < (unsigned)fieldWidth) s += ' ';
  if (s.length() > (unsigned)fieldWidth) s = s.substring(0, fieldWidth);
  lcd.print(s);
}
