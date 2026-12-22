/* the side's pages while the glass shows WIFI SCAN, see tube_air.c */
#pragma once
#include "tube_side.h"

enum { AL_OPEN, AL_OLD, AL_WPA2, AL_WPA3, AL_HIDDEN, AL_YOURS, AL_WIFI6, AL_WIDE, AIR_LAMPS };      // the receiver's lights

void side_net(const side_env_t *e, const side_net_t *s);
void side_channels(const side_env_t *e, const side_channels_t *s);
void side_talk(const side_env_t *e, const side_talk_t *s);
void side_all(const side_env_t *e, const side_all_t *s);
void side_radio(const side_env_t *e, const side_radio_t *g, float dt, int fresh);      // fresh: all of it again
int  side_radio_ahead(const side_env_t *e, int lamps, int rows);        // its still part made ahead, rows of it
