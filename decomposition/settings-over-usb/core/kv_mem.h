/* kv.h in memory, with NVS's rules: for the PC's checks and the page's twin. the board has kv_nvs.c instead.
 * nothing is written to a disk or to the browser's storage: what a person types into the twin goes when the page does */
#pragma once

/* every write fails from now on (1) or works again (0): a flash that does not take it */
void kv_mem_fail(int on);

/* all kept items gone: a board after an erase */
void kv_mem_clear(void);
