"""Grava a telemetria MQTT do ESP32 em CSV (use durante os ensaios da Etapa G).
Uso:  python logger_mqtt.py [arquivo.csv]
Ajuste BROKER e TOPICO para os mesmos valores de include/secrets.h."""
import csv, json, sys
import paho.mqtt.client as mqtt

BROKER = "broker.emqx.io"
PORTA = 1883
TOPICO = "seu/prefixo/camara01/telemetria"   # MQTT_TOPIC_BASE + /telemetria
ARQ = sys.argv[1] if len(sys.argv) > 1 else "telemetria.csv"

COLUNAS = ["epoch", "up_s", "t1", "t2", "tf1", "tf2", "u1", "u2", "sensor_ref", "temp", "temp_f",
           "umid", "dT", "vel_c_min", "vel_ur_min", "rul_min", "t_limite", "h1_min", "h2_min",
           "t_lin_h1", "t_lin_h2", "t_mod_h1", "t_mod_h2", "rul_modelo_min", "t_quente", "v_quente", "t_norm_min", "alvo_norm", "ldr", "porta_aberta",
           "conforme", "evento", "evento_nome", "rssi"]

f = open(ARQ, "a", newline="", encoding="utf-8")
w = csv.DictWriter(f, fieldnames=COLUNAS, extrasaction="ignore")
if f.tell() == 0:
    w.writeheader()

def on_connect(c, u, flags, rc, props=None):
    print("Conectado:", rc)
    c.subscribe(TOPICO, qos=1)

def on_message(c, u, msg):
    try:
        d = json.loads(msg.payload)
    except ValueError:
        return
    w.writerow({k: ("" if v is None else v) for k, v in d.items()})
    f.flush()
    print(f"T1={d.get('t1')}  T2={d.get('t2')}  v={d.get('vel_c_min')}  "
          f"RUL={d.get('rul_min')}  ev={d.get('evento_nome')}")

cli = mqtt.Client(mqtt.CallbackAPIVersion.VERSION2)
cli.on_connect = on_connect
cli.on_message = on_message
cli.connect(BROKER, PORTA, 60)
cli.loop_forever()
