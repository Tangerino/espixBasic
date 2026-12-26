"""A BASIC program that talks to a web server, without blocking Python.

The device must be on the network first. With Wi-Fi, for example:

    import network
    wlan = network.WLAN(network.STA_IF)
    wlan.active(True)
    wlan.connect("ssid", "password")

Copy http_get.bas next to this file.
"""

import asyncio

import mpbasic
from mpbasic import net

# The program may connect to this host and port, and to no other.
vm = mpbasic.load("http_get.bas", modules=net.words(hosts=["example.com:80"]))
asyncio.run(mpbasic.run(vm))
