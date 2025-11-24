#include <WiFi.h>
#include <esp_now.h>
#include <PubSubClient.h>
#include <WebServer.h>
#include <Preferences.h>

// ==========================================
// CONFIGURAÇÕES GLOBAIS
// ==========================================
const int PINO_SENSOR_LOCAL = 35; 
const long INTERVALO_LEITURA_LOCAL = 10000; 

// Estruturas de dados
typedef struct struct_message {
  int id;
  float leitura;
} struct_message;

struct_message incomingData;

// Armazena a última leitura de cada sensor (0 a 20)
float ultimasLeituras[21]; 
unsigned long ultimaAtualizacao[21]; 

// Objetos
WiFiClient espClient;
PubSubClient client(espClient);
WebServer server(80);
Preferences preferences; 

// Variáveis de Controle
String ssid_conf, pass_conf, mqtt_server_conf, prop_conf;
bool modoAP = false;
unsigned long tempoInicioAP = 0;
unsigned long ultimoTempoLeitura = 0;

// ==========================================
// FUNÇÕES AUXILIARES
// ==========================================

void carregarPreferencias() {
  preferences.begin("iot_config", true); 
  ssid_conf = preferences.getString("ssid", "");
  pass_conf = preferences.getString("pass", "");
  mqtt_server_conf = preferences.getString("mqtt_ip", "192.168.0.100"); 
  prop_conf = preferences.getString("prop", "fazenda_esperanca");
  preferences.end();
}

void salvarPreferencias(String n_ssid, String n_pass, String n_mqtt, String n_prop) {
  preferences.begin("iot_config", false); 
  preferences.putString("ssid", n_ssid);
  preferences.putString("pass", n_pass);
  preferences.putString("mqtt_ip", n_mqtt);
  preferences.putString("prop", n_prop);
  preferences.end();
}

void publicarMQTT(String id_sensor, float leitura) {
  if (!client.connected()) return;
  
  String base = "rural_iot/" + prop_conf + "/" + id_sensor;
  client.publish((base + "/leitura").c_str(), String(leitura).c_str());
}

// Callback ESP-NOW (Recebimento)
void OnDataRecv(const esp_now_recv_info_t * info, const uint8_t *incomingDataPtr, int len) {
  memcpy(&incomingData, incomingDataPtr, sizeof(incomingData));
  
  if (incomingData.id > 0 && incomingData.id <= 20) {
    ultimasLeituras[incomingData.id] = incomingData.leitura;
    ultimaAtualizacao[incomingData.id] = millis();
  }

  if (!modoAP && client.connected()) {
    String nomeSensor = "sensor_" + String(incomingData.id);
    publicarMQTT(nomeSensor, incomingData.leitura);
  }
}

// --- NOVA FUNÇÃO: ESCANEIA E MONTA LISTA HTML ---
String getWifiListHTML() {
  String options = "";
  int n = WiFi.scanNetworks();
  if (n == 0) {
    options = "<option value=''>Nenhuma rede encontrada</option>";
  } else {
    options += "<option value=''>Selecione uma rede...</option>";
    for (int i = 0; i < n; ++i) {
      // Cria um item no menu para cada rede encontrada
      // Ex: <option value='NomeDaRede'>NomeDaRede (-60dBm)</option>
      options += "<option value='" + WiFi.SSID(i) + "'>";
      options += WiFi.SSID(i) + " (" + String(WiFi.RSSI(i)) + "dBm)";
      options += "</option>";
    }
  }
  return options;
}

// ==========================================
// PÁGINAS WEB (HTML)
// ==========================================

void handleRoot() {
  String html = "<html><head><meta name='viewport' content='width=device-width, initial-scale=1'>";
  html += "<style>body{font-family:Arial;text-align:center;} table{margin:auto;border-collapse:collapse;} td,th{border:1px solid #ddd;padding:8px;} tr:nth-child(even){background-color:#f2f2f2;} th{background-color:#4CAF50;color:white;}</style>";
  html += "<meta http-equiv='refresh' content='5'>"; 
  html += "</head><body>";
  
  html += "<h2>Gateway Rural: " + prop_conf + "</h2>";
  
  if (modoAP) {
    html += "<h3 style='color:red;'>MODO CONFIGURACAO (AP)</h3>";
  } else {
    html += "<h3 style='color:green;'>Conectado: " + ssid_conf + "</h3>";
    String estadoMQTT = client.connected() ? "<span style='color:green'>ONLINE</span>" : "<span style='color:red'>OFFLINE</span>";
    html += "<p>MQTT: " + estadoMQTT + "</p>";
  }

  html += "<h3>Ultimas Leituras</h3>";
  html += "<table><tr><th>Sensor</th><th>Valor</th><th>Tempo (s)</th></tr>";
  html += "<tr><td>Gateway (Local)</td><td>" + String(ultimasLeituras[0]) + "</td><td>" + String((millis() - ultimaAtualizacao[0])/1000) + "s atras</td></tr>";

  for(int i=1; i<=20; i++) {
    if(ultimasLeituras[i] != -1) { 
      long segundos = (millis() - ultimaAtualizacao[i]) / 1000;
      String cor = (segundos > 120) ? "red" : "black"; 
      html += "<tr style='color:" + cor + "'><td>Sensor " + String(i) + "</td><td>" + String(ultimasLeituras[i]) + "</td><td>" + String(segundos) + "s atras</td></tr>";
    }
  }
  html += "</table>";
  html += "<br><br><a href='/config'><button style='padding:15px; font-size:16px;'>CONFIGURAR WIFI</button></a>";
  html += "</body></html>";
  
  server.send(200, "text/html", html);
}

// --- PÁGINA DE CONFIGURAÇÃO ATUALIZADA (COM SCAN) ---
void handleConfig() {
  // Faz o scan das redes (pode demorar uns 2-3 segundos)
  String listaRedes = getWifiListHTML();

  String html = "<html><head><meta name='viewport' content='width=device-width, initial-scale=1'></head><body style='font-family:Arial; text-align:center;'>";
  html += "<h2>Configurar Conexao</h2>";
  html += "<form action='/save' method='POST'>";
  
  html += "Nome Propriedade:<br><input type='text' name='prop' value='" + prop_conf + "'><br><br>";
  
  html += "<strong>Selecionar WiFi:</strong><br>";
  html += "<select name='ssid_select' style='padding:10px; width:200px;' onchange='document.getElementById(\"ssid_manual\").value = this.value'>";
  html += listaRedes;
  html += "</select><br><br>";

  html += "Ou digite (Rede Oculta):<br><input type='text' id='ssid_manual' name='ssid' value='" + ssid_conf + "'><br>";
  
  html += "Senha WiFi:<br><input type='password' name='pass' value='" + pass_conf + "'><br><br>";
  html += "IP Servidor MQTT:<br><input type='text' name='mqtt' value='" + mqtt_server_conf + "'><br><br>";
  
  html += "<input type='submit' value='SALVAR E REINICIAR' style='padding:15px; background-color:#4CAF50; color:white; border:none; border-radius:4px;'>";
  html += "</form>";
  html += "<br><a href='/'>Voltar</a>";
  html += "</body></html>";
  server.send(200, "text/html", html);
}

void handleSave() {
  if (server.hasArg("ssid") && server.hasArg("pass")) {
    salvarPreferencias(server.arg("ssid"), server.arg("pass"), server.arg("mqtt"), server.arg("prop"));
    String html = "<html><head><meta name='viewport' content='width=device-width, initial-scale=1'></head>";
    html += "<body style='font-family:Arial; text-align:center;'><h1>Salvo!</h1><p>Reiniciando sistema...</p><p>Reconecte no seu WiFi novo em 30s.</p></body></html>";
    server.send(200, "text/html", html);
    delay(2000);
    ESP.restart();
  } else {
    server.send(400, "text/plain", "Dados invalidos");
  }
}

// ==========================================
// SETUP
// ==========================================
void setup() {
  Serial.begin(115200);
  pinMode(PINO_SENSOR_LOCAL, INPUT);
  
  for(int i=0; i<21; i++) ultimasLeituras[i] = -1;

  carregarPreferencias();
  
  // Inicia WiFi em modo AP+STA (necessário para o Scan funcionar bem enquanto o AP está ativo)
  WiFi.mode(WIFI_AP_STA);
  
  Serial.println("Tentando conectar WiFi: " + ssid_conf);
  if (ssid_conf != "") {
    WiFi.begin(ssid_conf.c_str(), pass_conf.c_str());
  }

  // Tenta conectar por 15 segundos
  unsigned long startAttempt = millis();
  bool conectado = false;
  while (millis() - startAttempt < 15000) {
    if (WiFi.status() == WL_CONNECTED) {
      conectado = true;
      break;
    }
    delay(500); Serial.print(".");
  }

  if (conectado) {
    Serial.println("\nConectado! IP: " + WiFi.localIP().toString());
    modoAP = false;
    client.setServer(mqtt_server_conf.c_str(), 1883);
  } else {
    Serial.println("\nFalha no WiFi. Iniciando Modo AP.");
    modoAP = true;
    WiFi.softAP("Gateway_Rural_Setup", "admin123456");
    
    IPAddress IP = WiFi.softAPIP();
    Serial.print("IP do AP: "); Serial.println(IP);
    tempoInicioAP = millis();
  }

  if (esp_now_init() != ESP_OK) {
    Serial.println("Erro ESP-NOW");
    ESP.restart();
  }
  
  esp_now_register_recv_cb(OnDataRecv); 

  server.on("/", handleRoot);
  server.on("/config", handleConfig);
  server.on("/save", HTTP_POST, handleSave);
  server.begin();
}

void reconnectMQTT() {
  if (client.connect("Gateway_Web", "admin", "admin123")) { 
    Serial.println("MQTT Reconectado");
  }
}

void loop() {
  server.handleClient(); 

  if (modoAP) {
    int clientesConectados = WiFi.softAPgetStationNum();
    if (clientesConectados == 0 && (millis() - tempoInicioAP > 60000)) { // 60s timeout
      Serial.println("Tempo esgotado. Reiniciando...");
      ESP.restart();
    }
  } 
  else {
    if (!client.connected()) {
      static unsigned long lastMqttTry = 0;
      if (millis() - lastMqttTry > 5000) {
        lastMqttTry = millis();
        reconnectMQTT();
      }
    } else {
      client.loop();
    }
  }

  unsigned long tempoAtual = millis();
  if (tempoAtual - ultimoTempoLeitura >= INTERVALO_LEITURA_LOCAL) {
    ultimoTempoLeitura = tempoAtual;
    
    int raw = analogRead(PINO_SENSOR_LOCAL);
    ultimasLeituras[0] = (float)raw; 
    ultimaAtualizacao[0] = millis();

    if (!modoAP && client.connected()) {
       publicarMQTT("sensor_gateway", ultimasLeituras[0]);
    }
  }
}