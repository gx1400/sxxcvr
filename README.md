## Setup on Raspberry Pi

Install dependencies:
```
sudo apt-get install --no-install-recommends git make g++ cmake libsoapysdr-dev libasound2-dev soapysdr-tools python3-soapysdr
```

Some prototype boards do not have the HAT identification EEPROM written.
If you have one of those, write it first by following
[EEPROM writing instructions](dts/README.md).

Compile and install SoapySDR module:
```
cd SoapySX
mkdir build
cd build
cmake ..
make
sudo make install
sudo ldconfig
```

Check that the module is found:
```
SoapySDRUtil --probe=driver=sx
```

### Other SX1255 boards

Boards with the same interface but different GPIO wiring can be used by
passing the GPIO line numbers as device arguments: `reset_gpio` (default 5),
`rx_gpio` and `tx_gpio` (defaults from the HAT version: 23/22, or 13/12 for
hardware 1.0). For example, the
[M17 Project SX1255 HAT](https://github.com/M17-Project/SX1255_HAT-hw)
has its reset on GPIO25 and a 32 MHz TCXO (detected automatically; sample
rates are then 32 MHz divided by 1536 down to 64, e.g. 125, 250 or 500 kHz):
```
SoapySDRUtil --probe="driver=sx,reset_gpio=25"
```
It has no HAT ID EEPROM, so load the device tree overlay from `dts/` in
`/boot/firmware/config.txt` instead.

## Features
SoapySX provides some support for timestamps which are used by some
applications to obtain a known timing relationship between transmitted and
received signals.
See the
[linear repeater example](example/linear_repeater.py)
for an example on using timestamps to obtain a constant, known latency
from received to transmitted signal.
