#ifndef STATIC_HISTOGRAMS_H
#define STATIC_HISTOGRAMS_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

int train_static_histograms(const char *packet_log_path, const char *output_path);
int get_static_cdf_for_portnum(uint8_t portnum, float *cdf, size_t *nsym);
bool static_histograms_ready(void);

#endif
