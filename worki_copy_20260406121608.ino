// IMPORTS : hardware
#include <ezButton.h>
#include <LiquidCrystal_I2C.h>
#include <Wire.h>
// IMPORTS : network
#include <WiFi.h>
#include "time.h"

//PERSISTENT MEMORY
#include <EEPROM.h>
#define EEPROM_SIZE 64 


// WiFi credentials
const char* ssid     = "YunchanPhone";
const char* password = "brawlstar";

// NTP / time config
const char* ntpServer          = "pool.ntp.org";
const long  gmtOffset_sec      = -28800; // GMT -8
const int   daylightOffset_sec = 3600;

// Initialize LCD (I2C address 0x27, 16 cols, 2 rows)
LiquidCrystal_I2C lcd(0x27, 16, 2);

/*
INITIALIZE BUTTONS AS OBJECTS
*/

// Button pins
#define B1 26
#define B2 27
#define B3 14
#define B4 25
#define B5 33
#define B6 12

struct Item {
  String name;
  int pin;
  int shelfLife;
  time_t addedTime;
  bool present;
  ezButton* button;  // Use pointer instead of object
};

Item items[] = {
  {"Meat", B1, 3, 0, false, nullptr},
  {"Cheese", B2, 10, 0, false, nullptr},
  {"Milk", B3, 7, 0, false, nullptr},
  {"Vegetables", B4, 5, 0, false, nullptr},
  {"Fruits", B5, 5, 0, false, nullptr},
  {"Eggs", B6, 14, 0, false, nullptr}
};

void saveItemToEEPROM(int index) {
    int addr = index * 5;  // 4 bytes for time_t + 1 byte for present

    // Write time
    uint32_t t = (uint32_t)items[index].addedTime;  
    EEPROM.put(addr, t);

    // Write present
    EEPROM.write(addr + 4, items[index].present ? 1 : 0);

    EEPROM.commit();  // Important on ESP32
}

int currentItem = 0;
unsigned long lastUpdate = 0;

void handleItemPress(int index) {
    time(&items[index].addedTime);
    items[index].present = true;

    int daysLeft = items[index].shelfLife;
    lcd.clear();
    lcd.setCursor(0,0);
    lcd.print(items[index].name + " ADDED");
    lcd.setCursor(0,1);
    lcd.print("Expires in " + String(daysLeft) + "d");

    Serial.println(items[index].name + " added. Expires in " + String(daysLeft) + " days");

    // Save to EEPROM
    saveItemToEEPROM(index);
}



//function to get days passed 
int getDaysLeft(Item item) {
  if (!item.present) return -1;
  time_t now;
  time(&now);
  int daysPassed = (now - item.addedTime) / 86400;
  return max(item.shelfLife - daysPassed, 0);
}

void loadItemsFromEEPROM() {
    for(int i=0; i < sizeof(items)/sizeof(items[0]); i++){
        int addr = i * 5;

        // Read time
        uint32_t t;
        EEPROM.get(addr, t);
        items[i].addedTime = (time_t)t;

        // Read present
        items[i].present = EEPROM.read(addr + 4) ? true : false;
    }
}


/*
THIS SECTION PRETTY MUCH IS JUST WIFI SETUP
*/
void setup() {
  Serial.begin(9600);

  Wire.begin(21, 22); // SDA, SCL
  lcd.init();
  lcd.backlight();
  lcd.setCursor(0, 0);
  lcd.print("Starting up...");

  lcd.clear();
  lcd.setCursor(0, 0);
  lcd.print("Connecting WiFi");

  WiFi.mode(WIFI_STA);
  WiFi.begin(ssid, password);

  for(int i = 0; i<6; i++) {
    items[i].button = new ezButton(items[i].pin);
    items[i].button->setDebounceTime(100);
  }

  //EEPROM STUFF
  EEPROM.begin(EEPROM_SIZE);
  loadItemsFromEEPROM();

  int attempts = 0;
  while (WiFi.status() != WL_CONNECTED && attempts < 40) {
      delay(500);
      Serial.print(".");
      lcd.setCursor(attempts % 16, 1);
      lcd.print(".");
      attempts++;
  }

  if (WiFi.status() == WL_CONNECTED) {
    lcd.clear();
    lcd.setCursor(0,0);
    lcd.print("WiFi Connected!");
    lcd.setCursor(0,1);
    lcd.print(WiFi.localIP());

    // Configure NTP
    configTime(gmtOffset_sec, daylightOffset_sec, ntpServer);
    lcd.clear();
    lcd.setCursor(0, 0);
    lcd.print("Syncing time...");

    struct tm timeinfo;
    int timeAttempts = 0;
    while (!getLocalTime(&timeinfo) && timeAttempts < 10) {
        Serial.println("Waiting for time...");
        lcd.setCursor(timeAttempts % 16, 1);
        lcd.print(".");
        delay(500);
        timeAttempts++;
    }

    lcd.clear();
    if (timeAttempts < 10) {
        lcd.print("Time synced!");
        Serial.println("Time synced!");
        delay(200);
        printLocalTime();
    } else {
        lcd.print("Time failed!");
        Serial.println("Failed to sync time.");
    }
    delay(1500);

  } else {
      Serial.println("\nWiFi Failed! Continuing without network.");
      lcd.clear();
      lcd.setCursor(0,0);
      lcd.print("WiFi Failed!");
      lcd.setCursor(0,1);
      lcd.print("No network.");
      delay(2000);
  }
}




/*
MAIN LOOP CHECKS FOR BUTTON PRESSES AND PERIODICALLY DISPAYS EXPIRY DATES
*/
void loop() {
  // Check buttons
  for(int i = 0; i < 6; i++){
    items[i].button->loop();
    if(items[i].button->isPressed()) handleItemPress(i);
  }

  // Update LCD every 3 seconds
  if(millis() - lastUpdate > 3000){
      lastUpdate = millis();
      lcd.clear();
      lcd.setCursor(0,0);
      lcd.print(items[currentItem].name);
      int days = getDaysLeft(items[currentItem]);
      lcd.setCursor(0,1);
      lcd.print(days >= 0 ? "Expires in " + String(days) + "d" : "Not in fridge");
      currentItem = (currentItem + 1) % (sizeof(items)/sizeof(items[0]));
  }
}

void printLocalTime() {
  struct tm timeinfo;
  if (!getLocalTime(&timeinfo)) {
    Serial.println("Failed to obtain time");
    return;
  }

  char buf[32];
  strftime(buf, sizeof(buf), "%a %b %d %Y %H:%M:%S", &timeinfo);
  lcd.clear();
  lcd.setCursor(0,0);
  lcd.print(buf);
}