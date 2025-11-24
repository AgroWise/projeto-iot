#include <WiFi.h>
#include <esp_now.h>

// --- CONFIGURAÇÕES DO SENSOR ---
const int SENSOR_ID = 1;       // <--- MUDE ISSO PARA CADA ESP (1 a 10)
const int PINO_LEITURA = 34;   // Pino ADC
uint8_t gatewayAddress[] = {0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF}; // <--- COLOCAR MAC DO GATEWAY AQUI

// Estrutura de dados
typedef struct struct_message {
  int id;
  float leitura;
  float bateria;
} struct_message;

struct_message myData;

// Callback de envio (para saber se o Gateway recebeu)
void OnDataSent(const uint8_t *mac_addr, esp_now_send_status_t status) {
  Serial.print("\r\nStatus de Envio: ");
  Serial.println(status == ESP_NOW_SEND_SUCCESS ? "Sucesso" : "Falha");
}

void setup() {
  Serial.begin(115200);
  WiFi.mode(WIFI_STA);

  // Inicializa ESP-NOW
  if (esp_now_init() != ESP_OK) {
    Serial.println("Erro ao iniciar ESP-NOW");
    return;
  }
  esp_now_register_send_cb(OnDataSent);

  // Registra o par (Gateway)
  esp_now_peer_info_t peerInfo = {};
  memcpy(peerInfo.peer_addr, gatewayAddress, 6);
  peerInfo.channel = 0;  
  peerInfo.encrypt = false;
  
  if (esp_now_add_peer(&peerInfo) != ESP_OK){
    Serial.println("Falha ao adicionar Gateway");
    return;
  }

  // --- LEITURA DOS DADOS ---
  // Simulação de leitura e conversão simples
  int analogVal = analogRead(PINO_LEITURA);
  myData.id = SENSOR_ID;
  myData.leitura = (analogVal * 3.3) / 4095.0; // Exemplo de conversão para Volts
  myData.bateria = 4.2; // Exemplo estático

  // --- ENVIO ---
  esp_now_send(gatewayAddress, (uint8_t *) &myData, sizeof(myData));
  
  // Espera um pouco para garantir o envio antes de dormir
  delay(100); 

  // --- DEEP SLEEP ---
  Serial.println("Dormindo por 10 min...");
  uint64_t tempo_sono = 10 * 60 * 1000000; // 10 minutos em microsegundos
  esp_sleep_enable_timer_wakeup(tempo_sono);
  esp_deep_sleep_start();
}

void loop() {
  // Nada aqui, o ESP dorme no setup
}