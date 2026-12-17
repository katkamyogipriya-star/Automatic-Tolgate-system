#include <SPI.h>
#include <MFRC522.h>
#include <Wire.h>
#include <LiquidCrystal_I2C.h>
#include <Servo.h>
#include <EEPROM.h>

#define SS_PIN 10
#define RST_PIN 9

#define ENTRY_IR 2
#define EXIT_IR 3
#define SERVO_PIN 6

MFRC522 rfid(SS_PIN, RST_PIN);
LiquidCrystal_I2C lcd(0x27, 16, 2);
Servo gate;

// Replace with your RFID card UID
byte authorizedUID[] = {0xDE, 0xAD, 0xBE, 0xEF};

const int DETECTED = LOW;
const int EEPROM_ADDRESS = 0;

int tripCount = 0;

bool gateOpen = false;
bool vehicleEntered = false;
bool vehicleExited = false;

unsigned long gateOpenTime = 0;
const unsigned long TIMEOUT = 15000;

void openGate() {
  gate.write(90);
  gateOpen = true;
  gateOpenTime = millis();

  lcd.clear();
  lcd.print("Access Granted");
  lcd.setCursor(0, 1);
  lcd.print("Gate Opening");
}

void closeGate() {
  gate.write(0);
  gateOpen = false;

  lcd.clear();
  lcd.print("Gate Closed");
  lcd.setCursor(0, 1);
  lcd.print("Trips: ");
  lcd.print(tripCount);
}

bool checkRFID() {
  if (!rfid.PICC_IsNewCardPresent())
    return false;

  if (!rfid.PICC_ReadCardSerial())
    return false;

  bool valid = (rfid.uid.size == sizeof(authorizedUID));

  if (valid) {
    for (byte i = 0; i < sizeof(authorizedUID); i++) {
      if (rfid.uid.uidByte[i] != authorizedUID[i]) {
        valid = false;
        break;
      }
    }
  }

  rfid.PICC_HaltA();
  rfid.PCD_StopCrypto1();

  return valid;
}

void setup() {
  Serial.begin(9600);

  pinMode(ENTRY_IR, INPUT);
  pinMode(EXIT_IR, INPUT);

  gate.attach(SERVO_PIN);
  gate.write(0);

  SPI.begin();
  rfid.PCD_Init();

  lcd.init();
  lcd.backlight();

  EEPROM.get(EEPROM_ADDRESS, tripCount);

  if (tripCount < 0 || tripCount > 100000) {
    tripCount = 0;
    EEPROM.put(EEPROM_ADDRESS, tripCount);
  }

  lcd.setCursor(0, 0);
  lcd.print("SMART TOLLGATE");
  lcd.setCursor(0, 1);
  lcd.print("Scan Your Card");

  Serial.println("RFID Tollgate Ready");
}

void loop() {

  // Scan RFID card
  if (!gateOpen && checkRFID()) {
    openGate();

    vehicleEntered = false;
    vehicleExited = false;
  }

  // Entry IR sensor
  if (gateOpen && !vehicleEntered &&
      digitalRead(ENTRY_IR) == DETECTED) {

    vehicleEntered = true;

    lcd.clear();
    lcd.print("Vehicle Entered");
    lcd.setCursor(0, 1);
    lcd.print("Please Proceed");
  }

  // Exit IR sensor
  if (gateOpen && vehicleEntered &&
      !vehicleExited &&
      digitalRead(EXIT_IR) == DETECTED) {

    vehicleExited = true;

    tripCount++;
    EEPROM.put(EEPROM_ADDRESS, tripCount);

    lcd.clear();
    lcd.print("Trip Count: ");
    lcd.print(tripCount);

    Serial.print("Trips: ");
    Serial.println(tripCount);

    if (tripCount % 10 == 0) {
      lcd.clear();
      lcd.print("20% DISCOUNT!");
      lcd.setCursor(0, 1);
      lcd.print("Eligible Reward");
      delay(1500);
    }
  }

  // Close gate after exit sensor clears
  if (gateOpen && vehicleExited &&
      digitalRead(EXIT_IR) != DETECTED) {

    delay(500);
    closeGate();

    vehicleEntered = false;
    vehicleExited = false;
  }

  // Timeout if vehicle does not pass
  if (gateOpen && !vehicleExited &&
      millis() - gateOpenTime > TIMEOUT) {

    closeGate();
    vehicleEntered = false;
    vehicleExited = false;
  }
}
