import os
import paho.mqtt.client as mqtt
from influxdb_client import InfluxDBClient, Point
from influxdb_client.client.write_api import SYNCHRONOUS

# --- CONFIGURAÇÕES (Podem vir de variáveis de ambiente do Docker) ---
MQTT_BROKER = os.getenv('MQTT_BROKER', 'mosquitto')
MQTT_PORT = int(os.getenv('MQTT_PORT', 1883))
MQTT_USER = os.getenv('MQTT_USER', 'admin')
MQTT_PASS = os.getenv('MQTT_PASS', 'admin123')
MQTT_TOPIC = "rural_iot/#"

INFLUX_URL = os.getenv('INFLUX_URL', 'http://influxdb:8086')
INFLUX_TOKEN = os.getenv('INFLUX_TOKEN', 'token-super-secreto-admin')
INFLUX_ORG = os.getenv('INFLUX_ORG', 'minha_organizacao')
INFLUX_BUCKET = os.getenv('INFLUX_BUCKET', 'sensor_data')

# --- CONFIGURAÇÃO INFLUXDB ---
client_influx = InfluxDBClient(url=INFLUX_URL, token=INFLUX_TOKEN, org=INFLUX_ORG)
write_api = client_influx.write_api(write_options=SYNCHRONOUS)

# --- CALLBACKS MQTT ---
def on_connect(client, userdata, flags, rc):
    print(f"Conectado ao MQTT com código: {rc}")
    client.subscribe(MQTT_TOPIC)

def on_message(client, userdata, msg):
    try:
        # Tópico esperado: rural_iot/fazenda_esperanca/sensor_gateway/leitura
        topic_parts = msg.topic.split('/')
        payload_str = msg.payload.decode('utf-8')

        # Validação simples
        if len(topic_parts) < 4:
            return

        # Extrai Tags do Tópico
        propriedade = topic_parts[1]
        sensor_id = topic_parts[2]
        tipo_dado = topic_parts[3] # ex: 'leitura' ou 'bateria'

        # Tenta converter o valor para número (float)
        try:
            valor = float(payload_str)
        except ValueError:
            print(f"Erro: Valor não numérico recebido: {payload_str}")
            return

        # Cria o Ponto para o InfluxDB
        point = Point("monitoramento") \
            .tag("propriedade", propriedade) \
            .tag("sensor", sensor_id) \
            .tag("tipo", tipo_dado) \
            .field("valor", valor)

        # Escreve no Banco
        write_api.write(bucket=INFLUX_BUCKET, org=INFLUX_ORG, record=point)
        print(f"Salvo: {propriedade} | {sensor_id} | {tipo_dado} = {valor}")

    except Exception as e:
        print(f"Erro ao processar mensagem: {e}")

# --- INICIALIZAÇÃO ---
client_mqtt = mqtt.Client()
client_mqtt.username_pw_set(MQTT_USER, MQTT_PASS)
client_mqtt.on_connect = on_connect
client_mqtt.on_message = on_message

print("Iniciando a ponte Python MQTT -> InfluxDB...")
try:
    client_mqtt.connect(MQTT_BROKER, MQTT_PORT, 60)
    client_mqtt.loop_forever()
except Exception as e:
    print(f"Falha na conexão MQTT: {e}")