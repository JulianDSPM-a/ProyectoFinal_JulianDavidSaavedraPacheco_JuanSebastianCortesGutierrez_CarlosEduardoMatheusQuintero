"""ESP32 WROOM: poll the Zybo over hardware I2C and relay its alerts to GasGuard."""
import binascii
import machine
import network
import ntptime
import os
import time

import config
from https_client import Client
from i2c_link import EMPTY_SESSION, ZyboLink
from journal import Journal


def run():
    if config.WIFI_SSID == "TU_WIFI_2_4_GHZ":
        raise ValueError("Completa el Wi-Fi en config.py")

    bus = machine.I2C(0, scl=machine.Pin(config.SCL_PIN), sda=machine.Pin(config.SDA_PIN), freq=100000)
    zybo = ZyboLink(bus, config.I2C_ADDRESS, time.sleep_ms)
    journal = Journal()
    wifi = network.WLAN(network.WLAN.IF_STA)
    wifi.active(True)

    now = time.ticks_ms()
    next_poll = next_connect = retry_at = next_i2c_log = now
    last_heartbeat = time.ticks_add(now, -config.HEARTBEAT_MS)
    last_change = now
    last_session = EMPTY_SESSION
    frame = None
    clock_synced = False
    client = None
    backoff = 2000

    print("GasGuard: ESP32 consulta a la Zybo en I2C 0x%02X" % config.I2C_ADDRESS)
    while True:
        now = time.ticks_ms()
        if time.ticks_diff(now, next_poll) >= 0:
            next_poll = time.ticks_add(now, 200)
            try:
                session, reading = zybo.telemetry()
                if session == EMPTY_SESSION:
                    nonce = os.urandom(8)
                    if nonce != EMPTY_SESSION:
                        zybo.establish_session(nonce)
                else:
                    if frame is None or session != last_session or reading["uptimeMs"] != frame["uptimeMs"]:
                        last_change = now
                    frame, last_session = reading, session
                    journal.begin_session(binascii.hexlify(session).decode())
                    zybo.receive_event(session, journal)
            except (OSError, ValueError) as exc:
                if time.ticks_diff(now, next_i2c_log) >= 0:
                    print("Enlace Zybo o almacenamiento pendiente:", exc)
                    next_i2c_log = time.ticks_add(now, 5000)

        if not wifi.isconnected():
            if time.ticks_diff(now, next_connect) >= 0:
                next_connect = time.ticks_add(now, 15000)
                try:
                    wifi.disconnect()
                    wifi.connect(config.WIFI_SSID, config.WIFI_PASSWORD)
                except OSError as exc:
                    print("Wi-Fi pendiente:", exc)
        elif time.ticks_diff(now, retry_at) >= 0:
            try:
                if not clock_synced:
                    ntptime.settime()
                    clock_synced = True
                if client is None:
                    client = Client(config.API_HOST, config.DEVICE_TOKEN, config.CA_FILE)
                if frame and time.ticks_diff(now, last_heartbeat) >= config.HEARTBEAT_MS:
                    online = time.ticks_diff(now, last_change) < 3000
                    client.post("heartbeat", {"frame": frame, "fpgaOnline": online})
                    last_heartbeat = now
                if journal.state["queue"]:
                    event = journal.state["queue"][0]
                    client.post("events", event)
                    journal.pop()
                    print("Evento recibido por GasGuard:", event["code"], event["seq"])
                backoff = 2000
                retry_at = time.ticks_add(time.ticks_ms(), 250)
            except (OSError, ValueError) as exc:
                print("Nube pendiente; eventos conservados:", exc)
                retry_at = time.ticks_add(time.ticks_ms(), backoff)
                backoff = min(backoff * 2, 60000)
        time.sleep_ms(50)


if __name__ == "__main__":
    run()
