#include <Wire.h>
#include <LiquidCrystal_I2C.h>
#include <DHT.h>

LiquidCrystal_I2C lcd(0x27, 16, 2);
#define DHTPIN PA0
#define DHTTYPE DHT11
DHT dht(DHTPIN, DHTTYPE);

HardwareSerial Serial2(PA3, PA2); // RX=PA3, TX=PA2

const int trigPin = PA9;
const int echoPin = PA8;
const int buzzerPin = PA1;

const int TANK_EMPTY_DIST = 60; 
const int TANK_FULL_DIST  = 8;  

String wifiStatus = "Connecting...";
String ipAddress = "0.0.0.0";
unsigned long lastScreenUpdate = 0;
int screenMode = 0; // 0 = Water Level, 1 = Climate, 2 = WiFi Info

void setup() {
  Serial.begin(9600);   
  Serial2.begin(9600);  
  
  pinMode(trigPin, OUTPUT);
  pinMode(echoPin, INPUT);
  pinMode(buzzerPin, OUTPUT);

  dht.begin();
  lcd.init();
  lcd.backlight();
  
  lcd.setCursor(0, 0);
  lcd.print("System Booting...");
  delay(1500);
  lcd.clear();
}

void loop() {
  // 1. Check for incoming Network status updates from NodeMCU
  if (Serial2.available() > 0) {
    String msg = Serial2.readStringUntil('\n');
    msg.trim();
    
    if (msg.startsWith("WIFI_CONNECTED:")) {
      wifiStatus = "Connected!";
      ipAddress = msg.substring(15); // Extract the IP address
    } else if (msg.equals("WIFI_FAILED")) {
      wifiStatus = "Failed!";
      ipAddress = "Check Router";
    }
  }

  // 2. Read Ultrasonic Distance Sensor
  digitalWrite(trigPin, LOW); delayMicroseconds(2);
  digitalWrite(trigPin, HIGH); delayMicroseconds(10);
  digitalWrite(trigPin, LOW);
  long duration = pulseIn(echoPin, HIGH);
  int distance = duration * 0.034 / 2;

  int waterLevelPercent = map(distance, TANK_EMPTY_DIST, TANK_FULL_DIST, 0, 100);
  waterLevelPercent = constrain(waterLevelPercent, 0, 100);

  // 3. Read DHT11 Climate Data
  float humidity = dht.readHumidity();
  float temperature = dht.readTemperature();
  if (isnan(humidity)) humidity = 0.0;
  if (isnan(temperature)) temperature = 0.0;

  // 4. Overfill Safety Buzzer Logic
  if (distance <= TANK_FULL_DIST && distance > 0) {
    digitalWrite(buzzerPin, HIGH);
  } else {
    digitalWrite(buzzerPin, LOW);
  }

  // 5. Stream Raw Measurements out to NodeMCU Web Engine
  Serial2.print(waterLevelPercent); Serial2.print(",");
  Serial2.print(distance);          Serial2.print(",");
  Serial2.print(temperature, 1);    Serial2.print(",");
  Serial2.println(humidity, 0);

  // 6. Handle 3-Way Alternating LCD Screen Display (Every 2.5 seconds)
  if (millis() - lastScreenUpdate > 2500) {
    lastScreenUpdate = millis();
    screenMode = (screenMode + 1) % 3; // Cycle through 0, 1, 2
    lcd.clear();
  }

  if (screenMode == 0) {
    // SCREEN 1: WATER TELEMETRY
    lcd.setCursor(0, 0); lcd.print("Level: "); lcd.print(waterLevelPercent); lcd.print("%");
    lcd.setCursor(0, 1); lcd.print("Dist:  "); lcd.print(distance); lcd.print("cm");
  } else if (screenMode == 1) {
    // SCREEN 2: ENVIRONMENT TELEMETRY
    lcd.setCursor(0, 0); lcd.print("Temp:  "); lcd.print(temperature, 1); lcd.print("C");
    lcd.setCursor(0, 1); lcd.print("Humid: "); lcd.print(humidity, 0); lcd.print("%");
  } else if (screenMode == 2) {
    // SCREEN 3: LIVE WI-FI STATUS & DASHBOARD IP URL
    lcd.setCursor(0, 0); lcd.print("WiFi: "); lcd.print(wifiStatus);
    lcd.setCursor(0, 1); lcd.print(ipAddress);
  }

  delay(500); 
}