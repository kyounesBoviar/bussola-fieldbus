# Serial terminal family (planned)

Text commands over a serial port, as a replacement for a general terminal
program when a device has a text debug interface. It will reuse
`core/link` and `core/session` unchanged and add a framing object that ends a
reply on a line terminator (CR, LF or CR LF, chosen per device).

To add it: one catalog row in `core/catalog/catalog.c` (set `available` to 1),
the framing in this folder, and its chapter in `report/`.
