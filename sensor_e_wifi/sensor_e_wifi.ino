#include <WiFi.h>
#include <esp_now.h>
#include <PubSubClient.h>

// ==========================================
// 1. CONFIGURAÇÕES DE REDE E MQTT
// ==========================================
const char* ssid = "Raimann_IOT";
const char* password = "ghisleniiot2023";

// Coloque o IP do seu computador onde está o Docker
const char* mqtt_server = "192.168.0.97"; 
const int mqtt_port = 1883;
const char* mqtt_user = "admin";
const char* mqtt_pass = "admin123";

// Nome da propriedade (usado na organização do tópico)
const String PROPRIEDADE = "fazenda_esperanca"; 

// ==========================================
// 2. CONFIGURAÇÕES DO SENSOR LOCAL
// ==========================================
// Pino 35 (ADC1) - Seguro para usar com Wi-Fi
const int PINO_SENSOR_LOCAL = 35; 

// Tempo entre leituras do sensor local (10 segundos)
const long INTERVALO_LEITURA = 10000; 
unsigned long ultimoTempoLeitura = 0;

// ==========================================

WiFiClient espClient;
PubSubClient client(espClient);

// Estrutura de dados (Igual ao código do Sensor Remoto)
typedef struct struct_message {
  int id;
  float leitura;
} struct_message;

struct_message incomingData;

void reconnect(); // Protótipo da função

// --- FUNÇÃO: Publicar no MQTT ---
void publicarDados(String id_sensor, float leitura) {
  // Monta tópico: rural_iot/fazenda_esperanca/sensor_X/leitura
  String base = "rural_iot/" + PROPRIEDADE + "/" + id_sensor;

  client.publish((base + "/leitura").c_str(), String(leitura).c_str());
  
  Serial.print(">> Enviado MQTT: ");
  Serial.println(base);
}

// --- CALLBACK: Dados Recebidos via ESP-NOW (CORRIGIDO PARA VERSÃO 3.0) ---
// O primeiro parâmetro mudou de 'const uint8_t * mac' para 'const esp_now_recv_info_t * info'
void OnDataRecv(const esp_now_recv_info_t * info, const uint8_t *incomingDataPtr, int len) {
  memcpy(&incomingData, incomingDataPtr, sizeof(incomingData));
  
  if (!client.connected()) reconnect();

  String nomeSensor = "sensor_" + String(incomingData.id);
  publicarDados(nomeSensor, incomingData.leitura);
  
  // Se precisasse ver o MAC de quem enviou, seria: info->src_addr
}

// --- FUNÇÃO: Sensor Local ---
void lerSensorLocal() {
  int valorAnalog = analogRead(PINO_SENSOR_LOCAL);
  
  Serial.print("Leitura Local (Pino 35): ");
  Serial.println(valorAnalog);
  
  if (!client.connected()) reconnect();

  // Publica como 'sensor_gateway'
  publicarDados("sensor_gateway", valorAnalog);
}

void reconnect() {
  while (!client.connected()) {
    Serial.print("Conectando MQTT...");
    // ID do Cliente deve ser único
    if (client.connect("Gateway_Central_01", mqtt_user, mqtt_pass)) {
      Serial.println("Conectado!");
    } else {
      Serial.print("Falha rc="); Serial.print(client.state()); delay(2000);
    }
  }
}

void setup() {
  Serial.begin(115200);
  pinMode(PINO_SENSOR_LOCAL, INPUT);

  WiFi.mode(WIFI_AP_STA);
  WiFi.begin(ssid, password);
  
  while (WiFi.status() != WL_CONNECTED) {
    delay(500); Serial.print(".");
  }
  Serial.println("\nIP: " + WiFi.localIP().toString());
  Serial.print("MAC Gateway: ");
  Serial.println(WiFi.macAddress()); // Anote este MAC para colocar nos sensores

  client.setServer(mqtt_server, mqtt_port);
  
  if (esp_now_init() != ESP_OK) {
    Serial.println("Erro ESP-NOW"); return;
  }
  esp_now_register_recv_cb(OnDataRecv);
}

void loop() {
  if (!client.connected()) reconnect();
  client.loop();

  unsigned long tempoAtual = millis();
  if (tempoAtual - ultimoTempoLeitura >= INTERVALO_LEITURA) {
    ultimoTempoLeitura = tempoAtual;
    lerSensorLocal();
  }
}