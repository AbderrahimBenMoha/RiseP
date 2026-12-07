#include <WiFi.h>
#include <FirebaseESP32.h> 
#include "FeatherShieldPinouts.h"
#include <ChainableLED.h>
#include <DHT.h>
#include <Wire.h>
#include <time.h>

// Configuration Wi-Fi et Firebase
#define WIFI_SSID "iPhone de Ahdi"
#define WIFI_PASSWORD "ahdidiahdi"

#define FIREBASE_URL "https://risep-4c817-default-rtdb.europe-west1.firebasedatabase.app/"
#define FIREBASE_SECRET "9ioUY0QCrS9zFDBDjLadYlKo3mUURnwwBKmHmA49"

FirebaseData fbdo;        
FirebaseData fbdoStream;  
FirebaseAuth auth;
FirebaseConfig config;

const String DEVICE_PATH = "/devices/esp32_plant_01";
const float Niveau_Eau_Min = 5.0; // Niveau minimal d'eau dans le réservoir (en cm)

// Temporisateurs et états
unsigned long previousTelemetryMillis = 0;
const long telemetryInterval = 5000; // Toutes les 5 secondes

// Temporisateur pour enregistrer l'humidité
unsigned long previousGraphMillis = 0;
const long graphInterval = 30000; // Toutes les 30 secondes

bool isManualWatering = false;
unsigned long manualPumpStartTime = 0;
const unsigned long MANUAL_DURATION = 5000; // Durée de l'arrosage manuel

// Évite les répétitions dans l'historique
bool wasWateringAuto = false;
bool wasTankEmpty = false;

// Arrosage automatique depuis l'application
bool autoWateringEnabled = true; 

int customR = 0, customG = 0, customB = 50; 

// Matériel
const int RELAY_PIN = A0;
const int MOISTURE_PIN = A2; 
const int LIGHT_PIN = A4;    
const int DHT_PIN = D4;

#define WATER_ADDR_LOW  0x77
#define WATER_ADDR_HIGH 0x78

ChainableLED leds(D2, D3, 1);
#define DHTTYPE DHT22
DHT dht(DHT_PIN, DHTTYPE);

int readWaterLevel() {
  uint32_t touch_val = 0;
  uint8_t trig_section = 0;
  Wire.requestFrom(WATER_ADDR_LOW, 8);
  for (int i = 0; i < 8; i++) { if (Wire.available() && Wire.read() > 100) touch_val |= (1 << i); }
  Wire.requestFrom(WATER_ADDR_HIGH, 12);
  for (int i = 0; i < 12; i++) { if (Wire.available() && Wire.read() > 100) touch_val |= (1 << (8 + i)); }
  while (touch_val & 0x01) { trig_section++; touch_val >>= 1; }
  return trig_section;
}

void updateCustomColor(String hex) {
  if (hex.startsWith("#")) hex.remove(0, 1);
  if (hex.length() == 6) {
    long number = strtol(hex.c_str(), NULL, 16);
    customR = (number >> 16) & 0xFF;
    customG = (number >> 8) & 0xFF;
    customB = number & 0xFF;
  }
}

// Fonctions pour l'historique
String getTimeString() {
  struct tm timeinfo;
  if (!getLocalTime(&timeinfo)) {
    return "1970-01-01T00:00:00Z"; // Heure par défaut si NTP échoue
  }
  char timeStringBuff[50];
  strftime(timeStringBuff, sizeof(timeStringBuff), "%Y-%m-%dT%H:%M:%SZ", &timeinfo);
  return String(timeStringBuff);
}

void enregistrerEvenement(String type, String message) {
  if (Firebase.ready()) {
    FirebaseJson eventJson;
    eventJson.set("type", type);
    eventJson.set("message", message);
    eventJson.set("timestamp", getTimeString());
    
    if (Firebase.pushJSON(fbdo, DEVICE_PATH + "/historique", eventJson)) {
      Serial.println("-> LOG ajoute : " + message);
    }
  }
}

void setup() {
  Serial.begin(115200);
  delay(1000);
  Serial.println("\nDemmarage RiseP...");

  pinMode(RELAY_PIN, OUTPUT);
  digitalWrite(RELAY_PIN, LOW); 
  dht.begin();
  Wire.begin();
  leds.setColorRGB(0, 0, 0, 50); // Bleu pendant la connexion Wi-Fi

  Serial.print("1. Connexion Wi-Fi a : ");
  Serial.println(WIFI_SSID);
  WiFi.begin(WIFI_SSID, WIFI_PASSWORD);

  unsigned long wifiStart = millis();
  while (WiFi.status() != WL_CONNECTED && millis() - wifiStart < 15000) {
    delay(500);
    Serial.print(".");
  }

  if (WiFi.status() == WL_CONNECTED) {
    Serial.println("\n2. Wi-Fi connecte - IP : " + WiFi.localIP().toString());
    configTime(0, 0, "pool.ntp.org");

    config.database_url = FIREBASE_URL;
    config.signer.tokens.legacy_token = FIREBASE_SECRET;
    Firebase.begin(&config, &auth);
    Firebase.reconnectWiFi(true);

    Serial.println("3. Demarrage Stream Firebase...");
    Firebase.beginStream(fbdoStream, DEVICE_PATH + "/commands");
    enregistrerEvenement("systeme", "Dispositif RiseP demarre");
  } else {
    Serial.println("\n[ERREUR] Echec Wi-Fi");
  }

  Serial.println("4. Entree dans loop() ...");
}

void loop() {
  // Commandes reçues depuis Firebase
  if (Firebase.readStream(fbdoStream)) {
    if (fbdoStream.streamAvailable()) {
      String path = fbdoStream.dataPath();
      
      if (path == "/pumpActive") {
        if (fbdoStream.boolData() && !isManualWatering) {
          isManualWatering = true;
          manualPumpStartTime = millis();
          enregistrerEvenement("arrosage_manuel", "Arrosage manuel lance depuis l'app (5s)");
        }
      } 
      else if (path == "/neopixelColor") {
        updateCustomColor(fbdoStream.stringData());
      } 
      else if (path == "/") {
        FirebaseJson json;
        json.setJsonData(fbdoStream.jsonString());
        FirebaseJsonData result;
        
        json.get(result, "pumpActive");
        if (result.success && result.boolValue && !isManualWatering) {
          isManualWatering = true;
          manualPumpStartTime = millis();
          enregistrerEvenement("arrosage_manuel", "Arrosage manuel lance depuis l'app (5s)");
        }
        json.get(result, "neopixelColor");
        if (result.success) updateCustomColor(result.stringValue);
      }
    }
  }

  // Lecture des capteurs
  int moisture = analogRead(MOISTURE_PIN);
  int light = analogRead(LIGHT_PIN);
  float humAir = dht.readHumidity();
  float tempAir = dht.readTemperature();
  bool Niveau_Eau_Bool = ((readWaterLevel() * 0.5) > Niveau_Eau_Min); // Niveau d'eau suffisant

  // Alerte quand le niveau d'eau change
  if (!Niveau_Eau_Bool && !wasTankEmpty) {
    enregistrerEvenement("alerte", "Niveau d'eau critique. Remplissage requis.");
    wasTankEmpty = true;
  } else if (Niveau_Eau_Bool && wasTankEmpty) {
    enregistrerEvenement("info", "Reservoir rempli.");
    wasTankEmpty = false;
  }

  // Gestion de la pompe et des LED
  if (isManualWatering) {
    // Arrosage manuel
    if ((millis() - manualPumpStartTime < MANUAL_DURATION) && Niveau_Eau_Bool) {
      digitalWrite(RELAY_PIN, HIGH);
      leds.setColorRGB(0, 50, 50, 50); 
    } else {
      digitalWrite(RELAY_PIN, LOW);
      isManualWatering = false;
      Firebase.setBool(fbdo, DEVICE_PATH + "/commands/pumpActive", false);
    }
  } 
  else {
    // Arrosage automatique
    if (autoWateringEnabled) {
      
      bool shouldWaterAuto = wasWateringAuto;

      // Seuils d'humidité
      if (moisture < 1000 && Niveau_Eau_Bool) {
        shouldWaterAuto = true;  
      } else if (moisture >= 1500 || !Niveau_Eau_Bool) {
        shouldWaterAuto = false; 
      }

      // Enregistre chaque changement d'état
      if (shouldWaterAuto && !wasWateringAuto) {
        enregistrerEvenement("arrosage_auto", "Arrosage automatique active (Sol sec)");
        wasWateringAuto = true;
      } else if (!shouldWaterAuto && wasWateringAuto) {
        enregistrerEvenement("arrosage_auto", "Arrosage automatique termine");
        wasWateringAuto = false;
      }

      // Allume ou éteint la pompe
      if (wasWateringAuto) {
        digitalWrite(RELAY_PIN, HIGH);
        leds.setColorRGB(0, 0, 50, 0); // Vert
      } else {
        digitalWrite(RELAY_PIN, LOW);
        if (moisture < 1000 && !Niveau_Eau_Bool) {
          leds.setColorRGB(0, 50, 0, 0); // Rouge
        } else {
          leds.setColorRGB(0, customR/2, customG/2, customB/2); // Couleur choisie
        }
      }
      
    } else {
      // Arrosage automatique arrêté
      digitalWrite(RELAY_PIN, LOW); 
      
      if (wasWateringAuto) {
        enregistrerEvenement("systeme", "Arrosage automatique desactive par l'utilisateur");
        wasWateringAuto = false;
      }
      
      if (moisture < 1000 && !Niveau_Eau_Bool) {
        leds.setColorRGB(0, 50, 0, 0); 
      } else {
        leds.setColorRGB(0, customR/2, customG/2, customB/2); 
      }
    }
  }

  // Configuration et télémétrie toutes les 5 secondes
  unsigned long currentMillis = millis();
  if (currentMillis - previousTelemetryMillis >= telemetryInterval) {
    previousTelemetryMillis = currentMillis;
    
    if (Firebase.ready()) {
      // Lit le réglage d'arrosage automatique
      if (Firebase.getBool(fbdo, DEVICE_PATH + "/config/autoWatering")) {
        autoWateringEnabled = fbdo.boolData();
      }

      // Envoie les mesures actuelles
      FirebaseJson json;
      json.set("soilMoisture", moisture);
      json.set("lightLevel", light);
      json.set("waterLevelOk", Niveau_Eau_Bool);
      if (!isnan(tempAir)) {
        json.set("temperature", tempAir);
        json.set("airHumidity", humAir);
      }
      Firebase.updateNode(fbdo, DEVICE_PATH + "/telemetry", json);
    }
  }

  // Enregistre l'humidité toutes les 30 secondes
  if (currentMillis - previousGraphMillis >= graphInterval) {
    previousGraphMillis = currentMillis;
    
    if (Firebase.ready()) {
      FirebaseJson graphJson;
      graphJson.set("moisture", moisture);
      graphJson.set("timestamp", getTimeString());
      
      if (Firebase.pushJSON(fbdo, DEVICE_PATH + "/moistureHistory", graphJson)) {
        Serial.println("-> Point d'humidite enregistre pour le graphique (" + String(moisture) + ")");
      }
    }
  }
}