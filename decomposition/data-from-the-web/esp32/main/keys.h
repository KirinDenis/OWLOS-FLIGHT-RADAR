/* keys: the WiFi's name and password, typed into the serial monitor and kept in NVS. never in the firmware, so a .bin
 * can be shared; never shown or logged, the password echoed as stars. type
 *   wifi     then the network's name, then its password (nothing for an open network)
 *   forget   the network kept is forgotten
 * a firmware for other people takes them from a web page over the same cable: decomposition/settings-over-usb */
#pragma once

/* what NVS keeps, "" for none. cap 33 and 65 */
void keys_load(char *ssid, int ssid_cap, char *pass, int pass_cap);
/* the task that reads the serial monitor's lines, on UART0 */
void keys_start(void);
