#pragma once
#include <stdbool.h>
bool hud_visible(void);
enum kind { IRQ_EVENT, SWITCH, WAKE, FRAME };
void trace_event(enum kind,unsigned);
unsigned idle_ticks(void);
void account(unsigned,unsigned);
void profile_key(unsigned);
void overlay(unsigned);
