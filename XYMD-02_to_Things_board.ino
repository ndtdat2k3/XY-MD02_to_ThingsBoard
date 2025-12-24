#include <WiFi.h>
#include <PubSubClient.h>
#include <ModbusMaster.h>
#include "secret.h"

// ================= CẤU HÌNH WIFI & THINGSBOARD =================
// const char* ssid = "******";           // Tên Wifi
// const char* password = "*******";  // Mật khẩu Wifi

// Server ThingsBoard Cloud (Bản Maker/Paid)
//const char* mqtt_server = "thingsboard.cloud"; 
//const int mqtt_port = 1883;

// Access Token của thiết bị Dat_test_XY_MD02
//const char* device_token = "***********"; 

// token và Wifi trong file secret

// ================= CẤU HÌNH MODBUS (RS485) =================
#define MAX485_DE_RE  4   // Chân kích hoạt gửi/nhận
#define RX_PIN       16   // RX2
#define TX_PIN       17   // TX2

ModbusMaster node;
WiFiClient espClient;
PubSubClient client(espClient);

unsigned long lastMsg = 0; // Biến đếm thời gian gửi dữ liệu

// --- Callback điều khiển chân DE/RE RS485 ---
void preTransmission() {
  digitalWrite(MAX485_DE_RE, HIGH); // Bật chế độ Gửi
}

void postTransmission() {
  digitalWrite(MAX485_DE_RE, LOW);  // Bật chế độ Nhận
}

// --- Hàm kết nối Wifi ---
void setup_wifi() {
  delay(10);
  Serial.println();
  Serial.print("Dang ket noi Wifi: ");
  Serial.println(ssid);

  WiFi.begin(ssid, password);

  while (WiFi.status() != WL_CONNECTED) {
    delay(500);
    Serial.print(".");
  }

  Serial.println("");
  Serial.println("Da ket noi Wifi!");
  Serial.print("IP address: ");
  Serial.println(WiFi.localIP());
}

// --- Hàm kết nối lại MQTT ---
void reconnect() {
  // Lặp lại cho đến khi kết nối được
  while (!client.connected()) {
    Serial.print("Dang ket noi ThingsBoard...");
    
    // Connect với User là Access Token
    if (client.connect("ESP32_Wroom_Client", device_token, NULL)) {
      Serial.println("THANH CONG!");
    } else {
      Serial.print("That bai, rc=");
      Serial.print(client.state());
      Serial.println(" thu lai sau 5 giay");
      delay(5000);
    }
  }
}

void setup() {
  // 1. Khởi động Serial Monitor
  Serial.begin(115200);

  // 2. Cấu hình chân RS485
  pinMode(MAX485_DE_RE, OUTPUT);
  digitalWrite(MAX485_DE_RE, LOW);

  // 3. Khởi động Serial2 cho Modbus
  Serial2.begin(9600, SERIAL_8N1, RX_PIN, TX_PIN);

  // 4. Cấu hình thư viện Modbus
  node.begin(1, Serial2); // ID cảm biến là 1
  node.preTransmission(preTransmission);
  node.postTransmission(postTransmission);

  // 5. Kết nối mạng
  setup_wifi();
  client.setServer(mqtt_server, mqtt_port);
}

void loop() {
  // Kiểm tra kết nối MQTT
  if (!client.connected()) {
    reconnect();
  }
  client.loop(); // Duy trì kết nối

  // --- ĐỌC CẢM BIẾN VÀ GỬI DỮ LIỆU (MỖI 2 GIÂY) ---
  unsigned long now = millis();
  if (now - lastMsg > 2000) {
    lastMsg = now;

    // Đọc Modbus
    uint8_t result = node.readInputRegisters(0x0001, 2);

    if (result == node.ku8MBSuccess) {
      // Xử lý dữ liệu
      float temp = node.getResponseBuffer(0) / 10.0;
      float humid = node.getResponseBuffer(1) / 10.0;

      Serial.printf("Doc duoc -> Temp: %.1f C, Humid: %.1f %%RH\n", temp, humid);

      // Tạo chuỗi JSON gửi lên ThingsBoard
      // Định dạng: {"temperature": 25.5, "humidity": 60.2}
      String payload = "{";
      payload += "\"temperature\":"; payload += String(temp); payload += ",";
      payload += "\"humidity\":"; payload += String(humid);
      payload += "}";

      // Chuyển sang char array
      char attributes[100];
      payload.toCharArray(attributes, 100);

      // Gửi MQTT
      client.publish("v1/devices/me/telemetry", attributes);
      Serial.println("-> Da gui len ThingsBoard!");

    } else {
      Serial.print("Loi doc Modbus: ");
      Serial.println(result, HEX);
    }
  }
}