#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include <pb_decode.h>
#include "meshtastic/mesh.pb.h"

#include "arithcode.h"
#include "static_histograms.h"

static bool g_trained;
static uint64_t g_counts[256][256];
static uint64_t g_totals[256];

static int hex_to_bytes_local(const char *hex, uint8_t *buf, size_t buflen)
{
    size_t hexlen = strlen(hex);
    if (hexlen % 2 != 0) return -1;

    size_t nbytes = hexlen / 2;
    if (nbytes > buflen) return -1;

    for (size_t i = 0; i < nbytes; i++) {
        unsigned int b;
        if (sscanf(hex + 2 * i, "%02x", &b) != 1) return -1;
        buf[i] = (uint8_t)b;
    }

    return (int)nbytes;
}

bool static_histograms_ready(void)
{
    return g_trained;
}

int train_static_histograms(const char *packet_log_path, const char *output_path)
{
    FILE *in = fopen(packet_log_path, "r");
    if (!in) {
        fprintf(stderr, "Error: cannot open training file '%s'\n", packet_log_path);
        return -1;
    }

    memset(g_counts, 0, sizeof(g_counts));
    memset(g_totals, 0, sizeof(g_totals));
    g_trained = false;

    char line[4096];
    uint8_t buf[2048];
    int lineno = 0;

    while (fgets(line, sizeof(line), in)) {
        ++lineno;

        size_t len = strlen(line);
        while (len > 0 && (line[len - 1] == '\n' || line[len - 1] == '\r' || line[len - 1] == ' ')) {
            line[--len] = '\0';
        }
        if (len == 0) continue;

        int nbytes = hex_to_bytes_local(line, buf, sizeof(buf));
        if (nbytes <= 16) continue;

        uint8_t *data_buf = buf + 16;
        size_t data_len = (size_t)nbytes - 16;

        meshtastic_data_t md = MESHTASTIC_DATA_INIT_DEFAULT;
        pb_istream_t s = pb_istream_from_buffer(data_buf, data_len);
        if (!pb_decode(&s, MESHTASTIC_DATA_FIELDS, &md)) {
            continue;
        }

        if (md.payload.size == 0) continue;

        uint8_t pn = (uint8_t)md.portnum;
        for (size_t i = 0; i < md.payload.size; i++) {
            uint8_t sym = md.payload.bytes[i];
            g_counts[pn][sym]++;
            g_totals[pn]++;
        }
    }

    fclose(in);

    FILE *out = fopen(output_path, "w");
    if (!out) {
        fprintf(stderr, "Warning: failed to open histogram output '%s'\n", output_path);
    } else {
        fprintf(out, "portnum,symbol,count,frequency\n");
        for (int pn = 0; pn < 256; pn++) {
            if (g_totals[pn] == 0) continue;
            for (int sym = 0; sym < 256; sym++) {
                uint64_t count = g_counts[pn][sym];
                if (count == 0) continue;
                double freq = (double)count / (double)g_totals[pn];
                fprintf(out, "%d,%d,%llu,%.8f\n", pn, sym, (unsigned long long)count, freq);
            }
        }
        fclose(out);
    }

    g_trained = true;
    return 0;
}

int get_static_cdf_for_portnum(uint8_t portnum, float *cdf, size_t *nsym)
{
    if (!g_trained || !cdf || !nsym) return -1;
    if (g_totals[portnum] == 0) return -1;

    int max_sym = -1;
    for (int i = 255; i >= 0; i--) {
        if (g_counts[portnum][i] > 0) {
            max_sym = i;
            break;
        }
    }

    if (max_sym < 0) return -1;

    size_t m = (size_t)max_sym + 1;
    if (m + 1 > CDF_MAX_SYMB) return -1;

    cdf[0] = 0.0f;
    double total = (double)g_totals[portnum];
    for (size_t i = 0; i < m; i++) {
        double p = (double)g_counts[portnum][i] / total;
        cdf[i + 1] = cdf[i] + (float)p;
    }

    cdf[m] = 1.0f;
    *nsym = m;
    return 0;
}
