// Settings you may want to change. Unlike secrets.h, this file is committed.
#ifndef SETTINGS_H
#define SETTINGS_H

// Quiet hours: the screen is not refreshed automatically from
// QUIET_HOURS_START up to QUIET_HOURS_END (hours 0-23, local time), because a
// refresh flashes the panel for about 20 seconds. The buttons still work.
// The first refresh of the day happens at QUIET_HOURS_END.
// Set both to the same hour to turn quiet hours off.
#define QUIET_HOURS_START 23
#define QUIET_HOURS_END 6

#endif
