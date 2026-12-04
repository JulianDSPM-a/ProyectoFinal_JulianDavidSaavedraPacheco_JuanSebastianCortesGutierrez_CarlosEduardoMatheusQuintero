"""Run manually from the MicroPython REPL: import diagnostico; diagnostico.run()."""
import machine
import network
import ntptime
import sys
import time

import config
from https_client import Client
from i2c_link import ZyboLink


def run():
    version = sys.implementation.version
    print("MicroPython: %d.%d.%d" % version[:3])
    print("Controlador I2C disponible:", hasattr(machine, "I2C"))

    if config.WIFI_SSID == "TU_WIFI_2_4_GHZ":
        raise ValueError("Completa WIFI_SSID y WIFI_PASSWORD en config.py")
    wifi = network.WLAN(network.WLAN.IF_STA)
    wifi.active(True)
    if not wifi.isconnected():
        wifi.connect(config.WIFI_SSID, config.WIFI_PASSWORD)
        deadline = time.ticks_add(time.ticks_ms(), 20000)
        while not wifi.isconnected() and time.ticks_diff(deadline, time.ticks_ms()) > 0:
            time.sleep_ms(250)
    if not wifi.isconnected():
        raise OSError("Wi-Fi sin conexión después de 20 s. Estado: " + str(wifi.status()))
    print("Wi-Fi: conectado")

    ntptime.settime()
    print("Hora UTC:", time.gmtime()[:6])
    api = Client(config.API_HOST, config.DEVICE_TOKEN, config.CA_FILE)
    status = api.get_status("config")
    if status != 200:
        raise OSError("Configuración GasGuard: HTTP " + str(status))
    print("HTTPS GasGuard: OK")

    # The read-only status route rejects a valid device role with 403. An unknown token gets 401.
    status = api.get_status("status")
    if status != 403:
        raise OSError("Validación de DEVICE_TOKEN: HTTP " + str(status))
    print("DEVICE_TOKEN: reconocido. Wi-Fi, hora y TLS listos.")


def run_i2c():
    """Read one telemetry snapshot without confirming or sending an event."""
    bus = machine.I2C(0, scl=machine.Pin(config.SCL_PIN), sda=machine.Pin(config.SDA_PIN), freq=100000)
    try:
        if config.I2C_ADDRESS not in bus.scan():
            raise OSError("No responde la Zybo en 0x%02X" % config.I2C_ADDRESS)
        _, frame = ZyboLink(bus, config.I2C_ADDRESS, time.sleep_ms).telemetry()
        print("I2C OK. Zybo lleva", frame["uptimeMs"], "ms. Gas:", frame["gas"])
    finally:
        bus.deinit()
