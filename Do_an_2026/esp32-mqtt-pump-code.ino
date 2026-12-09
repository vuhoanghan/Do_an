#define MQTT_MAX_PACKET_SIZE 1024 // Mở rộng bộ đệm nhận gói tin bắt tay TLS mã hóa
#include <Wire.h>
#include <SPI.h>
#include <SD.h>
#include <Adafruit_Sensor.h>
#include <Adafruit_BME280.h>
#include <BH1750.h>
#include "RTClib.h"
#include <WiFi.h>
#include <WiFiClientSecure.h> 
#include <PubSubClient.h>     
#include <ArduinoJson.h>
#include <time.h>             // Thư viện xử lý thời gian tiêu chuẩn C
#include <esp_sntp.h>         // Callback nhận sự kiện đồng bộ giờ NTP thành công
#include <esp_task_wdt.h>     // Thư viện Watchdog Timer chống treo cứng phần cứng
#include <Preferences.h>      // Lưu cấu hình Auto/ngưỡng ẩm vào Flash NVS phòng mất điện/offline

#define WDT_TIMEOUT 45        // Watchdog 45 giây

// --- CẤU HÌNH WI-FI ---
const char* ssid = "vuhoanghan";
const char* password = "13052004";

// --- CẤU HÌNH MQTTS HIVEMQ (CỔNG BẢO MẬT 8883) ---
const char* mqtt_server = "3130605c7a334c9ea10c3090a18418b0.s1.eu.hivemq.cloud"; 
const int mqtt_port = 8883;                                  
const char* mqtt_user = "daonhattan";                  
const char* mqtt_pass = "Qwe12345";                  
const char* mqtt_topic = "api/sensor-data";                  
const char* pump_cmd_topic = "bkhn/thang/pump/control";
const char* pump_cfg_topic = "bkhn/thang/pump/config";
const char* backend_hb_topic = "bkhn/thang/backend/heartbeat";

// --- CHỨNG CHỈ CA ROOT LETS ENCRYPT (ISRG ROOT X1) CỦA HIVEMQ ---
const char* CA_CERTIFICATE = 
"-----BEGIN CERTIFICATE-----\n"
"MIIFazCCA1OgAwIBAgIRAIIQz7DSQONZRGPgu2OCiwAwDQYJKoZIhvcNAQELBQAw\n"
"TzELMAkGA1UEBhMCVVMxKTAnBgNVBAoTIEludGVybmV0IFNlY3VyaXR5IFJlc2Vh\n"
"cmNoIEdyb3VwMRUwEwYDVQQDEwxJU1JHIFJvb3QgWDEwHhcNMTUwNjA0MTEwNDM4\n"
"WhcNMzUwNjA0MTEwNDM4WjBPMQswCQYDVQQGEwJVUzEpMCcGA1UEChMgSW50ZXJu\n"
"ZXQgU2VjdXJpdHkgUmVzZWFyY2ggR3JvdXAxFTATBgNVBAMTDElTUkcgUm9vdCBY\n"
"MTCCAiIwDQYJKoZIhvcNAQEBBQADggIPADCCAgoCggIBAK3oJHP0FDfzm54rVygc\n"
"h77ct984kIxuPOZXoHj3dcKi/vVqbvYATyjb3miGbESTtrFj/RQSa78f0uoxmyF+\n"
"0TM8ukj13Xnfs7j/EvEhmkvBioZxaUpmZmyPfjxwv60pIgbz5MDmgK7iS4+3mX6U\n"
"A5/TR5d8mUgjU+g4rk8Kb4Mu0UlXjIB0ttov0DiNewNwIRt18jA8+o+u3dpjq+sW\n"
"T8KOEUt+zwvo/7V3LvSye0rgTBIlDHCNAymg4VMk7BPZ7hm/ELNKjD+Jo2FR3qyH\n"
"B5T0Y3HsLuJvW5iB4YlcNHlsdu87kGJ55tukmi8mxdAQ4Q7e2RCOFvu396j3x+UC\n"
"B5iPNgiV5+I3lg02dZ77DnKxHZu8A/lJBdiB3QW0KtZB6awBdpUKD9jf1b0SHzUv\n"
"KBds0pjBqAlkd25HN7rOrFleaJ1/ctaJxQZBKT5ZPt0m9STJEadao0xAH0ahmbWn\n"
"OlFuhjuefXKnEgV4We0+UXgVCwOPjdAvBbI+e0ocS3MFEvzG6uBQE3xDk3SzynTn\n"
"jh8BCNAw1FtxNrQHusEwMFxIt4I7mKZ9YIqioymCzLq9gwQbooMDQaHWBfEbwrbw\n"
"qHyGO0aoSCqI3Haadr8faqU9GY/rOPNk3sgrDQoo//fb4hVC1CLQJ13hef4Y53CI\n"
"rU7m2Ys6xt0nUW7/vGT1M0NPAgMBAAGjQjBAMA4GA1UdDwEB/wQEAwIBBjAPBgNV\n"
"HRMBAf8EBTADAQH/MB0GA1UdDgQWBBR5tFnme7bl5AFzgAiIyBpY9umbbjANBgkq\n"
"hkiG9w0BAQsFAAOCAgEAVR9YqbyyqFDQDLHYGmkgJykIrGF1XIpu+ILlaS/V9lZL\n"
"ubhzEFnTIZd+50xx+7LSYK05qAvqFyFWhfFQDlnrzuBZ6brJFe+GnY+EgPbk6ZGQ\n"
"3BebYhtF8GaV0nxvwuo77x/Py9auJ/GpsMiu/X1+mvoiBOv/2X/qkSsisRcOj/KK\n"
"NFtY2PwByVS5uCbMiogziUwthDyC3+6WVwW6LLv3xLfHTjuCvjHIInNzktHCgKQ5\n"
"ORAzI4JMPJ+GslWYHb4phowim57iaztXOoJwTdwJx4nLCgdNbOhdjsnvzqvHu7Ur\n"
"TkXWStAmzOVyyghqpZXjFaH3pO3JLF+l+/+sKAIuvtd7u+Nxe5AW0wdeRlN8NwdC\n"
"jNPElpzVmbUq4JUagEiuTDkHzsxHpFKVK7q4+63SM1N95R1NbdWhscdCb+ZAJzVc\n"
"oyi3B43njTOQ5yOf+1CceWxG1bQVs5ZufpsMljq4Ui0/1lvh+wjChP4kqKOJ2qxq\n"
"4RgqsahDYVvTH9w7jXbyLeiNdd8XM2w9U/t7y0Ff/9yi0GE44Za4rF2LN9d11TPA\n"
"mRGunUHBcnWEvgJBQl9nJEiU0Zsnvgc/ubhPgXRR4Xq37Z0j4r7g1SgEEzwxA57d\n"
"emyPxgcYxn/eR44/KJ4EBs+lVDR3veyJm+kXQ99b21/+jh5Xos1AnX5iItreGCc=\n"
"-----END CERTIFICATE-----\n";

#define SOIL_MOISTURE_PIN 34
#define RELAY_PIN         26
#define SD_CS_PIN         5

// Hằng số hiệu chuẩn cảm biến đất khớp với Backend (sensor.service.ts)
const float SOIL_ADC_DRY = 2627.0f; // 0%
const float SOIL_ADC_WET = 884.0f;  // 100%

Adafruit_BME280 bme;
BH1750 lightMeter;
RTC_DS3231 rtc;
Preferences prefs;

WiFiClientSecure espClient;
PubSubClient mqttClient(espClient);

// Thiết lập định thời gửi tin: 15 phút (900000 ms)
unsigned long previousMillis = -900000;  
const unsigned long interval = 900000;   

bool sdCardReady = false;
bool rtcReady = false;
bool ntpSynced = false;
volatile bool ntpJustSynced = false;
unsigned long lastNtpRetryMillis = 0;
const unsigned long ntpRetryIntervalMs = 60000; // Thử gọi lại NTP mỗi 60 giây nếu chưa đồng bộ được
unsigned long lastMqttRetryAttempt = 0; // Quản lý thời gian thử lại MQTT phi tuần tự
bool isPumpOn = false;
int lastSentSoilRaw = -1;
unsigned long lastFastPublishMillis = 0;
const unsigned long pumpActivePublishInterval = 5000; // Khi bơm đang chạy, gửi cập nhật mỗi 5 giây
const unsigned long soilChangeDebounceMs = 3000;      // Gửi ngay sau 3 giây nếu độ ẩm đất thay đổi đáng kể
const int soilChangeThreshold = 60;                   // Ngưỡng thay đổi ADC (~3.4%) để kích hoạt gửi nhanh

// Trạng thái cấu hình đồng bộ từ Backend & kiểm tra Backend còn sống hay đã tắt
bool isAutoMode = true;
float localMoistureMin = 70.0f;
float localMoistureMax = 80.0f;
unsigned long lastBackendSeenMillis = 0;
unsigned long mqttConnectedAtMillis = 0;
bool hasSeenBackendOnce = false;
const unsigned long backendTimeoutMs = 45000;         // Quá 45s không thấy heartbeat -> coi như máy tính/Backend đã tắt

void onNtpTimeSync(struct timeval *tv) {
  ntpJustSynced = true;
}

void connectWiFi() {
  Serial.print("Đang kết nối Wi-Fi lần đầu...");
  WiFi.begin(ssid, password);
  
  int timeout = 0;
  while (WiFi.status() != WL_CONNECTED && timeout < 20) {
    delay(500);
    Serial.print(".");
    timeout++;
  }
  
  if (WiFi.status() == WL_CONNECTED) {
    Serial.println("\nĐã kết nối Wi-Fi thành công!");
  } else {
    Serial.println("\nKhông có Wi-Fi lúc khởi động! Hệ thống chạy Offline.");
  }
}

// Chuyển sang cơ chế Non-blocking (Không chặn)
bool reconnectMqtt() {
  if (mqttClient.connected()) return true;
  if (WiFi.status() != WL_CONNECTED) return false; 

  unsigned long now = millis();
  // Chỉ thử kết nối lại sau mỗi 5 giây, không chặn cứng luồng xử lý
  if (now - lastMqttRetryAttempt > 5000) {
    lastMqttRetryAttempt = now;
    
    Serial.print("Đang bắt tay mã hóa TLS với HiveMQ Cloud (Non-blocking)...");
    String clientId = "ESP32_PeachNode_" + String(random(0, 1000));
    
    if (mqttClient.connect(clientId.c_str(), mqtt_user, mqtt_pass)) {
      Serial.println("Kết nối bảo mật THÀNH CÔNG!");
      mqttConnectedAtMillis = millis();
      mqttClient.subscribe(pump_cmd_topic, 1);
      mqttClient.subscribe(pump_cfg_topic, 1);
      mqttClient.subscribe(backend_hb_topic);
      Serial.println("Đã Subscribe các topic điều khiển, cấu hình & heartbeat!");
      return true;
    } else {
      Serial.printf("Thất bại, rc=%d. Sẽ thử lại ở chu kỳ sau.\n", mqttClient.state());
    }
  }
  return false;
}

uint32_t getAvailableTimestamp() {
  time_t sysTime = time(nullptr);
  if (ntpSynced && sysTime > 1735689600) {
    return (uint32_t)sysTime;
  }
  if (rtcReady) {
    DateTime rtcNow = rtc.now();
    if (rtcNow.unixtime() > 1735689600) {
      return rtcNow.unixtime();
    }
  }
  return (uint32_t)sysTime;
}

String buildJsonString(uint32_t epochTime, float t, float h, float lx, int soil) {
  StaticJsonDocument<512> doc; 
  doc["device_id"] = "ESP32_Peach_Node";
  doc["timestamp"] = epochTime; 
  doc["temp"] = t;
  doc["hum"] = h;
  doc["lux"] = lx;
  doc["soil"] = (float)soil; 
  
  String output;
  serializeJson(doc, output);
  return output;
}

void saveDataToSD(uint32_t epochTime, float t, float h, float lx, int soil) {
  if (!sdCardReady) return;
  
  File dataFile = SD.open("/offline_data.csv", FILE_APPEND);
  if (dataFile) {
    dataFile.printf("%u,%.2f,%.2f,%.2f,%d\n", 
                    epochTime, t, h, lx, soil);
    dataFile.close();
    Serial.println("[SD] -> Đã lưu gói dữ liệu đệm an toàn vào thẻ nhớ.");
  } else {
    Serial.println("[SD] -> Thất bại! Không mở được file đệm để lưu.");
  }
}

// Tối ưu hóa hàm đồng bộ: giải phóng bộ nhớ lập tức và khống chế số lượng gói tin gửi để chống sụp nguồn
void syncOfflineData() {
  if (!sdCardReady) return;
  if (WiFi.status() != WL_CONNECTED || !mqttClient.connected()) return;
  if (!SD.exists("/offline_data.csv")) return;
  
  Serial.println("\n[SD] Phát hiện vết dữ liệu offline cũ! Tiến hành đồng bộ bù qua MQTTS...");
  File dataFile = SD.open("/offline_data.csv", FILE_READ);
  if (!dataFile) return;
  
  File tempFile = SD.open("/temp_data.csv", FILE_WRITE);
  if (!tempFile) {
    dataFile.close();
    return;
  }
  
  int syncedCount = 0;
  const int maxSyncPerCycle = 10;
  
  while (dataFile.available()) {
    esp_task_wdt_reset();
    
    {
      String line = dataFile.readStringUntil('\n');
      line.trim();
      if (line.length() == 0) continue;
      
      bool currentLineSynced = false;
      
      if (syncedCount < maxSyncPerCycle) {
        String tokens[8];
        int tokenCount = 0;
        int lastIdx = 0;
        
        for (int i = 0; i < line.length(); i++) {
          if (line.charAt(i) == ',') {
            tokens[tokenCount++] = line.substring(lastIdx, i);
            lastIdx = i + 1;
            if (tokenCount >= 7) break;
          }
        }
        tokens[tokenCount++] = line.substring(lastIdx); 
        
        if (tokenCount >= 5) {
          uint32_t t_time = strtoul(tokens[0].c_str(), NULL, 10);
          float t_temp  = tokens[1].toFloat();
          float t_hum   = tokens[2].toFloat();
          float t_lux   = tokens[3].toFloat();
          int t_soil    = tokens[4].toInt();
          
          String jsonPayload = buildJsonString(t_time, t_temp, t_hum, t_lux, t_soil);
          
          Serial.printf("[Tái đồng bộ MQTTS] Đang đẩy lại gói tin mốc: %u\n", t_time);
          if (mqttClient.publish(mqtt_topic, jsonPayload.c_str())) {
            currentLineSynced = true;
            syncedCount++;
            delay(500);
          }
        }
      }
      
      if (!currentLineSynced) {
        tempFile.println(line);
      }
    }
  }
  
  dataFile.close();
  tempFile.close();
  
  SD.remove("/offline_data.csv");
  if (SD.exists("/temp_data.csv")) {
    if (SD.rename("/temp_data.csv", "/offline_data.csv")) {
      Serial.println("[SD] -> Đã cập nhật file dữ liệu offline thành công.");
    } else {
      Serial.println("[SD] -> Lỗi đổi tên file tạm!");
    }
  }
  
  if (syncedCount > 0) {
    Serial.printf("[SD] -> Đã đồng bộ thành công %d gói tin cũ trong chu kỳ này.\n", syncedCount);
  }
}

void mqttCallback(char* topic, byte* payload, unsigned int length) {
  String message;
  for (int i = 0; i < length; i++) {
    message += (char)payload[i];
  }

  String topicStr = String(topic);

  if (topicStr == String(backend_hb_topic)) {
    lastBackendSeenMillis = millis();
    hasSeenBackendOnce = true;
    return;
  }

  if (topicStr == String(pump_cfg_topic)) {
    StaticJsonDocument<256> doc;
    DeserializationError error = deserializeJson(doc, message);
    if (!error) {
      if (doc.containsKey("isAuto")) {
        bool newAuto = doc["isAuto"];
        if (newAuto != isAutoMode) {
          isAutoMode = newAuto;
          prefs.putBool("isAuto", isAutoMode);
        }
      }
      if (doc.containsKey("moistureMin") && !doc["moistureMin"].isNull()) {
        float newMin = doc["moistureMin"];
        if (abs(newMin - localMoistureMin) > 0.01f) {
          localMoistureMin = newMin;
          prefs.putFloat("mMin", localMoistureMin);
        }
      }
      if (doc.containsKey("moistureMax") && !doc["moistureMax"].isNull()) {
        float newMax = doc["moistureMax"];
        if (abs(newMax - localMoistureMax) > 0.01f) {
          localMoistureMax = newMax;
          prefs.putFloat("mMax", localMoistureMax);
        }
      }
      Serial.printf("[MQTT] -> Đồng bộ cấu hình: isAuto=%d, Min=%.1f%%, Max=%.1f%%\n",
                    isAutoMode, localMoistureMin, localMoistureMax);
    }
    return;
  }
  
  if (topicStr == String(pump_cmd_topic)) {
    lastBackendSeenMillis = millis();
    hasSeenBackendOnce = true;
    StaticJsonDocument<256> doc;
    DeserializationError error = deserializeJson(doc, message);
    if (!error) {
      String state = doc["state"];
      if (state == "ON") {
        digitalWrite(RELAY_PIN, HIGH);
        isPumpOn = true;
        Serial.println("[MQTT] -> Nhận lệnh BẬT BƠM từ Web");
      } else if (state == "OFF") {
        digitalWrite(RELAY_PIN, LOW);
        isPumpOn = false;
        Serial.println("[MQTT] -> Nhận lệnh TẮT BƠM từ Web");
      }
    } else {
      Serial.println("[MQTT] -> Lỗi phân tích JSON lệnh điều khiển bơm!");
    }
  }
}

void setup() {
  Serial.begin(115200);
  
  prefs.begin("agri-cfg", false);
  isAutoMode = prefs.getBool("isAuto", true);
  localMoistureMin = prefs.getFloat("mMin", 70.0f);
  localMoistureMax = prefs.getFloat("mMax", 80.0f);
  Serial.printf("-> [NVS] Tải cấu hình đã lưu: isAuto=%d, Min=%.1f%%, Max=%.1f%%\n",
                isAutoMode, localMoistureMin, localMoistureMax);

  digitalWrite(RELAY_PIN, LOW);
  pinMode(RELAY_PIN, OUTPUT);

  WiFi.setAutoReconnect(true); 
  WiFi.persistent(true);       
  
  connectWiFi();

  Wire.begin(21, 22);
  if (rtc.begin()) {
    rtcReady = true;
    if (rtc.lostPower()) {
      Serial.println("RTC bị mất nguồn đệm! Tiến hành nạp lại thời gian biên dịch (UTC)...");
      rtc.adjust(DateTime(F(__DATE__), F(__TIME__)) - TimeSpan(0, 7, 0, 0));
    }
  } else {
    rtcReady = false;
    Serial.println("Không tìm thấy module RTC!");
  }

  sntp_set_time_sync_notification_cb(onNtpTimeSync);
  
  if (WiFi.status() == WL_CONNECTED) {
    Serial.println("Phát hiện Wi-Fi! Đang đồng bộ giờ chuẩn Google NTP vào hệ thống lõi TLS...");
    configTime(25200, 0, "time.google.com", "pool.ntp.org");
    
    struct tm timeinfo;
    if (getLocalTime(&timeinfo, 5000)) { 
      time_t nowEpoch = time(nullptr);
      if (nowEpoch > 1735689600) {
        ntpSynced = true;
        ntpJustSynced = false;
        if (rtcReady) {
          rtc.adjust(DateTime((uint32_t)nowEpoch));
          Serial.printf("-> Đồng bộ NTP thành công & đã cập nhật giờ UTC (%u) vào chip RTC DS3231!\n", (uint32_t)nowEpoch);
        } else {
          Serial.println("-> Đồng bộ giờ nội bộ ESP32 từ NTP thành công! Sẵn sàng bắt tay TLS.");
        }
      }
    } else if (rtcReady) {
      Serial.println("-> Lỗi NTP! Tự động lấy mốc giờ RTC nạp vào lõi mạng dự phòng (sẽ tự đồng bộ lại NTP sau)...");
      struct timeval tv;
      tv.tv_sec = rtc.now().unixtime();
      tv.tv_usec = 0;
      settimeofday(&tv, NULL);
    }
  } else if (rtcReady) {
    Serial.println("Hệ thống Offline! Nạp mốc giờ RTC vật lý vào hệ thống lõi mạng.");
    struct timeval tv;
    tv.tv_sec = rtc.now().unixtime();
    tv.tv_usec = 0;
    settimeofday(&tv, NULL);
  }

  espClient.setCACert(CA_CERTIFICATE); 
  espClient.setTimeout(15); 
  mqttClient.setServer(mqtt_server, mqtt_port);
  mqttClient.setCallback(mqttCallback);

  Serial.print("Đang khởi tạo thẻ SD...");
  if (SD.begin(SD_CS_PIN)) {
    Serial.println("Thành công!");
    sdCardReady = true;
  } else {
    Serial.println("Thất bại!");
    sdCardReady = false;
  }

  if (!bme.begin(0x76, &Wire)) Serial.println("Không tìm thấy BME280!");
  if (!lightMeter.begin(BH1750::CONTINUOUS_HIGH_RES_MODE)) Serial.println("Không tìm thấy BH1750!");

  esp_task_wdt_config_t wdt_config = {
      .timeout_ms = WDT_TIMEOUT * 1000, 
      .idle_core_mask = 0,             
      .trigger_panic = true            
  };
  esp_task_wdt_init(&wdt_config);      
  esp_task_wdt_add(NULL);              
  Serial.println("-> [WDT] Hệ thống Watchdog Core v3 đã kích hoạt thành công.");
}

void loop() {
  esp_task_wdt_reset();

  if (WiFi.status() == WL_CONNECTED && !mqttClient.connected()) {
    reconnectMqtt();
  }

  long sumMoisture = 0;
  for (int i = 0; i < 10; i++) {
    sumMoisture += analogRead(SOIL_MOISTURE_PIN);
    delay(2);
  }
  int soilMoistureRaw = sumMoisture / 10;

  unsigned long currentMillis = millis();

  // Nếu SNTP vừa đồng bộ xong (lúc mới có Wi-Fi lại hoặc tự đồng bộ định kỳ) -> ghi ngược giờ UTC chuẩn vào chip RTC DS3231
  if (ntpJustSynced) {
    ntpJustSynced = false;
    time_t nowEpoch = time(nullptr);
    if (nowEpoch > 1735689600) {
      ntpSynced = true;
      if (rtcReady) {
        rtc.adjust(DateTime((uint32_t)nowEpoch));
        Serial.printf("-> [NTP->RTC] Đã tự động đồng bộ giờ UTC chuẩn (%u) vào chip RTC DS3231!\n", (uint32_t)nowEpoch);
      }
    }
  }

  // Nếu lúc khởi động bị mất Wi-Fi/lỗi NTP -> tự động gọi lại NTP khi có Wi-Fi mà không cần bấm Reset
  if (!ntpSynced && WiFi.status() == WL_CONNECTED &&
      (lastNtpRetryMillis == 0 || currentMillis - lastNtpRetryMillis >= ntpRetryIntervalMs)) {
    lastNtpRetryMillis = currentMillis;
    Serial.println("-> [NTP] Đã có Wi-Fi, đang tự động đồng bộ lại giờ chuẩn Google NTP...");
    configTime(25200, 0, "time.google.com", "pool.ntp.org");
  }

  // Xác định Backend trên máy tính còn đang chạy hay đã tắt
  bool backendOnline = false;
  if (mqttClient.connected()) {
    if (hasSeenBackendOnce) {
      backendOnline = (currentMillis - lastBackendSeenMillis <= backendTimeoutMs);
    } else {
      backendOnline = (currentMillis - mqttConnectedAtMillis < 20000);
    }
  }

  // Khi mất Wi-Fi/MQTT HOẶC máy tính (Backend) đã tắt -> ESP32 tự đo & điều khiển bơm tại chỗ nếu đang ở chế độ Auto
  if (!backendOnline && isAutoMode) {
    float soilPct = ((SOIL_ADC_DRY - (float)soilMoistureRaw) * 100.0f) / (SOIL_ADC_DRY - SOIL_ADC_WET);
    if (soilPct < 0.0f) soilPct = 0.0f;
    if (soilPct > 100.0f) soilPct = 100.0f;

    float stopThreshold = min(100.0f, min(localMoistureMax, localMoistureMin + 2.0f));
    if (soilPct < localMoistureMin) {
      if (!isPumpOn) {
        digitalWrite(RELAY_PIN, HIGH);
        isPumpOn = true;
        Serial.printf("[LOCAL AUTO] Backend Offline -> Đất khô (%.1f%% < %.1f%%) -> TỰ BẬT BƠM\n", soilPct, localMoistureMin);
      }
    } else if (soilPct >= stopThreshold) {
      if (isPumpOn) {
        digitalWrite(RELAY_PIN, LOW);
        isPumpOn = false;
        Serial.printf("[LOCAL AUTO] Backend Offline -> Đủ ẩm (%.1f%% >= %.1f%%) -> TỰ TẮT BƠM\n", soilPct, stopThreshold);
      }
    }
  }

  bool periodicDue = (currentMillis - previousMillis >= interval);
  bool initialPublishDue = (mqttClient.connected() && backendOnline && lastSentSoilRaw < 0 && (currentMillis - lastFastPublishMillis >= 1000));
  bool pumpActiveDue = (mqttClient.connected() && backendOnline && isPumpOn && (currentMillis - lastFastPublishMillis >= pumpActivePublishInterval));
  bool soilChangedDue = (mqttClient.connected() && backendOnline && lastSentSoilRaw >= 0 &&
                         abs(soilMoistureRaw - lastSentSoilRaw) >= soilChangeThreshold &&
                         (currentMillis - lastFastPublishMillis >= soilChangeDebounceMs));

  if (periodicDue || initialPublishDue || pumpActiveDue || soilChangedDue) {
    previousMillis = currentMillis;
    lastFastPublishMillis = currentMillis;

    Serial.println("\n--- CHU KỲ ĐO ĐẠC & GỬI DỮ LIỆU ---");
    uint32_t activeTimestamp = getAvailableTimestamp(); 

    float temp = bme.readTemperature();
    float hum = bme.readHumidity();
    float lux = lightMeter.readLightLevel();

    String currentPayload = buildJsonString(activeTimestamp, temp, hum, lux, soilMoistureRaw);

    if (WiFi.status() == WL_CONNECTED && mqttClient.connected() && backendOnline) {
      syncOfflineData(); 
      
      Serial.printf("-> Backend Online: Publish Real-time. Timestamp: %u | Soil ADC: %d\n", activeTimestamp, soilMoistureRaw);
      if (mqttClient.publish(mqtt_topic, currentPayload.c_str())) {
        lastSentSoilRaw = soilMoistureRaw;
        Serial.println("-> Publish lên HiveMQ thành công!");
      } else {
        Serial.println("-> Lỗi publish MQTT! Chuyển hướng lưu SD dự phòng.");
        saveDataToSD(activeTimestamp, temp, hum, lux, soilMoistureRaw);
      }
    } else {
      Serial.printf("-> Mất mạng hoặc Backend Offline: Lưu dữ liệu vào thẻ SD. Timestamp: %u | Soil ADC: %d\n", activeTimestamp, soilMoistureRaw);
      saveDataToSD(activeTimestamp, temp, hum, lux, soilMoistureRaw);
    }
  } 

  if (mqttClient.connected()) {
    mqttClient.loop(); 
  }
  delay(10); 
}
