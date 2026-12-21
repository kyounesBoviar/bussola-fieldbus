# Bus monitor family (planned)

Passive listening on an RS-485 bus: no transmission, frames split by silence
and decoded with the Modbus framings already in `families/modbus`. Needs a
receive-only adapter or an adapter whose driver keeps the transmitter off.
