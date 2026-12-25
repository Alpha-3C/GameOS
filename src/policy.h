#pragma once
#include <stdbool.h>
extern volatile unsigned policy, water, underruns, max_delay;
extern volatile bool pressure;
void policy_key(unsigned key);
void sample_frame(unsigned dt);
void metrics_reset(void);
void metrics_report(void);
void stress(void);
