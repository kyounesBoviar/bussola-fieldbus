# CAN family (planned)

Classical CAN and CAN FD (ISO 11898-1 and -2). Unlike the other families it
needs a new link type, because CAN adapters are not serial ports: SocketCAN on
Linux, vendor libraries on macOS and Windows. It will be added as
`core/link/link_can.c` plus `platform/<os>/can_<os>.c`.
