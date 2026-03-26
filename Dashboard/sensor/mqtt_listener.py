import os
import sys
import json
import time

BASE_DIR = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
sys.path.append(BASE_DIR)

os.environ.setdefault("DJANGO_SETTINGS_MODULE", "dashboard.settings")

import django
django.setup()

from django.db import close_old_connections
from django.utils import timezone
from datetime import timedelta

from sensor.models import SensorData, FallEvent, Notification

import paho.mqtt.client as mqtt

BROKER = "localhost"
PORT = 1884

TOPIC_SENSOR = "device/sensor"
TOPIC_FALL = "device/fall"

ALERT_COOLDOWN = 30  

def create_notification(message, level="critical"):
    close_old_connections()

    time_limit = timezone.now() - timedelta(seconds=ALERT_COOLDOWN)

    if not Notification.objects.filter(
        message=message,
        timestamp__gte=time_limit
    ).exists():
        Notification.objects.create(
            message=message,
            level=level
        )


def on_connect(client, userdata, flags, rc):
    print("MQTT connected:", rc)
    client.subscribe([
        (TOPIC_SENSOR, 0),
        (TOPIC_FALL, 0)
    ])


def on_message(client, userdata, msg):
    print(f"{msg.topic}: {msg.payload.decode()}")

    try:
        close_old_connections()
        data = json.loads(msg.payload.decode())
        if msg.topic == TOPIC_SENSOR:
            hr = data.get("heart_rate")
            temp = data.get("temperature")
            spo2 = data.get("spo2")

            SensorData.objects.create(
                heart_rate=hr,
                temperature=temp,
                spo2=spo2
            )
            if temp is not None and temp >= 38.0:
                create_notification(f"🌡️ High temperature: {temp} °C")

            if hr is not None and (hr <= 50 or hr >= 120):
                create_notification(f"❤️ Abnormal heart rate: {hr} BPM")

            if spo2 is not None and spo2 <= 92:
                create_notification(f"🩸 Low SpO₂: {spo2} %")

            print("Sensor data saved")

        elif msg.topic == TOPIC_FALL:
            FallEvent.objects.create(
                severity=data.get("severity", "normal"),
                message=data.get("message", "Fall detected")
            )

            create_notification("⚠️ Fall detected")

            print("Fall event saved")

    except Exception as e:
        print("Error:", e)

    finally:
        close_old_connections()


def main():
    client = mqtt.Client()
    client.on_connect = on_connect
    client.on_message = on_message

    client.connect(BROKER, PORT, 60)

    print("MQTT Listener running...")
    client.loop_forever()

if __name__ == "__main__":
    main()
