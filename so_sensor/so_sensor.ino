#include <WiFi.h>
#include <esp_now.h>

// ====================================================
// CONFIGURAÇÕES
// ====================================================
const int SENSOR_ID = 2; 
const long INTERVALO_ENVIO_MS = 10000; // 10 segundos em milissegundos

// MAC DO GATEWAY (O seu MAC)
uint8_t gatewayAddress[] = {0x00, 0x4B, 0x12, 0xEF, 0x4E, 0x94}; 
const int PINO_SENSOR = 35;

// ====================================================

typedef struct struct_message {
  int id;
  float leitura;
} struct_message;

struct_message myData;
esp_now_peer_info_t peerInfo;
unsigned long tempoAnterior = 0;

// Callback de envio (Mantendo o cast para evitar aquele erro de compilação)
void OnDataSent(const uint8_t *mac_addr, esp_now_send_status_t status) {
  // Opcional: Acender um LED rápido aqui para indicar que enviou
  // Serial.print status se estiver com PC ligado
}

void setup() {
  Serial.begin(115200);
  
  // Configurações iniciais
  WiFi.mode(WIFI_STA);
  // (Opcional) Tentar fixar o canal do Wi-Fi para ser mais rápido, se souber qual o Gateway usa
  // esp_wifi_set_channel(1, WIFI_SECOND_CHAN_NONE);

  if (esp_now_init() != ESP_OK) {
    Serial.println("Erro ESP-NOW");
    ESP.restart();
  }

  // Registra callback com o 'fix' de compatibilidade
  esp_now_register_send_cb((esp_now_send_cb_t)OnDataSent);

  // Adiciona Gateway
  memcpy(peerInfo.peer_addr, gatewayAddress, 6);
  peerInfo.channel = 0;  
  peerInfo.encrypt = false;
  
  if (esp_now_add_peer(&peerInfo) != ESP_OK){
    Serial.println("Falha ao adicionar par");
  }
  
  Serial.println("Sensor Iniciado (Modo Contínuo)");
}

void loop() {
  unsigned long tempoAtual = millis();

  // Verifica se passaram 10 segundos (10000 ms)
  if (tempoAtual - tempoAnterior >= INTERVALO_ENVIO_MS) {
    // Atualiza o tempo para a próxima contagem
    tempoAnterior = tempoAtual;

    // 1. Ler Sensor
    int leituraRaw = analogRead(PINO_SENSOR);
    
    // 2. Preparar Dados
    myData.id = SENSOR_ID;
    myData.leitura = (float)leituraRaw;

    // 3. Enviar
    Serial.print("Enviando leitura: ");
    Serial.println(myData.leitura);
    
    esp_err_t result = esp_now_send(gatewayAddress, (uint8_t *) &myData, sizeof(myData));
    
    if (result != ESP_OK) {
      Serial.println("Erro no envio");
    }
  }
  
  // Aqui o ESP32 fica "livre" nos outros 9.9 segundos
  // Você poderia ler botões ou piscar LEDs aqui sem travar o envio.
}