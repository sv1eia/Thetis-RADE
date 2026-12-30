/*---------------------------------------------------------------------------*\

  radc_demod_v2.c  (port of RADAE.receiver pilots=False + RADEv2Receiver._detect_eoo)

\*---------------------------------------------------------------------------*/

/*
  Copyright (C) 2025 David Rowe (original RADE reference implementation)
  Copyright (C) 2026 Christos Nikolaou (SV1EIA) <sv1eia@gmail.com> - C port
  BSD-2-Clause (see LICENSE).
*/

#include "radc_demod_v2.h"
#include <math.h>

void radc_demod_v2_frame(const radc_modem_v2 *m, float *z_hat, const radc_cf *rx_i,
                         int time_offset, int correct_time_offset) {
    const int M = m->m, Ncp = m->ncp, Ns = m->ns, Nc = m->nc, sym_len = m->m + m->ncp;

    /* Per symbol: remove CP at (Ncp+time_offset), DFT (Wfwd) -> Nc carriers. */
    radc_cf rx_sym[RADC_V2_NS][RADC_V2_NC];
    for (int s = 0; s < Ns; s++) {
        const radc_cf *rx_dash = &rx_i[s * sym_len + Ncp + time_offset];
        for (int c = 0; c < Nc; c++) {
            radc_cf acc = radc_czero();
            for (int n = 0; n < M; n++)
                acc = radc_cadd(acc, radc_cmul(rx_dash[n], m->Wfwd[n][c]));
            rx_sym[s][c] = acc;
        }
    }

    /* correct_time_offset: per-carrier phase exp(j * (-correct_time_offset) * w[c]). */
    for (int c = 0; c < Nc; c++) {
        radc_cf ph = radc_cexpj((float)(-correct_time_offset) * m->w[c]);
        for (int s = 0; s < Ns; s++)
            rx_sym[s][c] = radc_cmul(rx_sym[s][c], ph);
    }

    /* QPSK demap: flatten (Ns,Nc) row-major -> z_hat[2k]=real, z_hat[2k+1]=imag. */
    int k = 0;
    for (int s = 0; s < Ns; s++)
        for (int c = 0; c < Nc; c++) {
            z_hat[2 * k]     = rx_sym[s][c].real;
            z_hat[2 * k + 1] = rx_sym[s][c].imag;
            k++;
        }
}

float radc_demod_v2_eoo_corr(const radc_modem_v2 *m, const radc_cf *rx_sym_td) {
    const int M = m->m, Ncp = m->ncp, Nc = m->nc;

    /* Channel estimate on the active carriers, H[c] = RX[c] / Pend[c] (Pend is real);
       all other bins are zero, so only the Nc carriers need transforming. */
    radc_cf H[RADC_V2_NC];
    for (int c = 0; c < Nc; c++) {
        radc_cf acc = radc_czero();
        for (int n = 0; n < M; n++)
            acc = radc_cadd(acc, radc_cmul(rx_sym_td[n], m->Wfwd[n][c]));
        H[c] = radc_cscale(acc, 1.0f / m->Pend[c].real);
    }

    /* h = IDFT(H); e_cp = energy in [0,Ncp) U [M-Ncp,M); e_total = all. */
    float e_total = 1e-12f, e_cp = 0.0f;
    for (int n = 0; n < M; n++) {
        radc_cf h = radc_czero();
        for (int c = 0; c < Nc; c++)
            h = radc_cadd(h, radc_cmul(H[c], m->Winv[c][n]));
        float e = radc_cabs2(h);
        e_total += e;
        if (n < Ncp || n >= M - Ncp) e_cp += e;
    }
    return e_cp / e_total;
}
