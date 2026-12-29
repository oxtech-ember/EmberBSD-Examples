# Ember Panel

Ember Panel is a full-screen Qt 6 Widgets home display for EmberBSD. It keeps a
local clock running without a network and shows the most recent weather and
home status values while MQTT is unavailable. A large touch button asks the
home automation service to refresh its weather value.

## MQTT contract

The panel connects to `127.0.0.1:1883` by default. Set
`EMBER_PANEL_MQTT_HOST` and `EMBER_PANEL_MQTT_PORT` to select another broker.
The broker should retain the two state messages so a restarted panel can show
them immediately. The panel subscribes at QoS 1 to:

| Topic | Retained JSON payload |
| --- | --- |
| `home/panel/weather` | `{"temperature_c":21.0,"summary":"Clear"}` |
| `home/panel/status` | `{"message":"Home ready"}` |

`temperature_c` must be a JSON number and `summary` and `message` must be JSON
strings. Invalid messages are ignored and the previous display stays visible.
When the touchscreen button is pressed, the panel publishes `weather` at QoS 1
to `home/panel/command/refresh`. The home automation service owns weather
collection and may publish the updated retained weather payload. The panel does
not need an Internet connection or a weather API.

The package installs a default XDG autostart entry in
`/usr/pkg/etc/xdg/autostart/ember-panel.desktop`. To run it manually, use
`ember-panel`; set the two MQTT environment variables first if needed.

## Install and check

Install `misc/ember-panel` from Ports and log into a graphical session that
supports XDG autostart. The broker must be reachable over a trusted network.
Use the loopback default for the local broker. This example does not implement
client authentication or TLS.

Run `sh vm.test` with the installed application and Mosquitto utilities.
The test runs a temporary loopback broker, loads retained values in a real
Qt window using the offscreen plugin, checks the clock and labels, and verifies
that the subscriber receives the refresh command. Physical display and touch
input require a separate device test.
