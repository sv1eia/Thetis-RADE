/*---------------------------------------------------------------------------*\

  radc_rx_v2.h

  RADE V2 receiver: the acquisition + frame-sync state machine that ties together
  AGC, CP-autocorrelation acquisition (radc_acq_v2), symbol extraction + demod
  (radc_demod_v2), the ML frame-sync net (radc_sync_v2), the neural decoder
  (radc_dec_v2), and EOO detection. Ported from RADEv2Receiver (radae/radae_v2.py)
  and the rx2.py driver loop.

  The caller drives it one symbol at a time: read rade_rx_v2_nin() samples, call
  rade_rx_v2_process(); it returns the number of decoded feature vectors (0, or
  frames_per_step=4 on a winning frame).

\*---------------------------------------------------------------------------*/

/*
  Copyright (C) 2025 David Rowe (original RADE reference implementation)
  Copyright (C) 2026 Christos Nikolaou (SV1EIA) <sv1eia@gmail.com> - C port
  BSD-2-Clause (see LICENSE).
*/

#ifndef RADC_RX_V2_H
#define RADC_RX_V2_H

#include "radc_modem_v2.h"
#include "radc_acq_v2.h"
#include "radc_demod_v2.h"
#include "radc_sync_v2.h"
#include "radc_dec_v2.h"
#include "radc_bpf.h"

#define RADC_V2_STATE_IDLE 0
#define RADC_V2_STATE_SYNC 1

typedef struct {
    radc_modem_v2  modem;
    radc_acq_v2    acq;            /* owns rx_buf, Ry_smooth, detection, SNR */
    radc_bpf       bpf;            /* input band-pass filter (shared complex_bpf) */
    int            bpf_en;
    RADESync       sync_model;
    RADEDecV2      dec_model;
    RADEDecV2State dec_state;

    /* Config (mirrors rx2.py args). */
    int   agc, fix_delta_hat, hangover, mute, limit_pitch, reset_output_on_resync;
    int   timing_adj_enable, verbose;
    int   timing_pi;               /* 1 (default): PI timing loop, 0: one-pole IIR */
    int   wrong_k_en;              /* 1 (default): wrong-carrier veto, in-sync check, mistune */
    int   time_offset, correct_time_offset;
    float agc_target;
    float agc_power;               /* smoothed input power for the AGC */
    float gain;                    /* AGC gain applied to the current block */

    /* State machine. */
    int   state, count, count1, n_acq, s, i, timing_adj;
    float freq_offset, delta_hat, freq_offset_g;
    float delta_rate;              /* PI timing loop: estimated drift, samples/symbol */
    int   delta_hat_g, new_sig_delta_hat, new_sig_f_hat;
    float frame_sync_even, frame_sync_odd;

    /* Symbol extraction. */
    radc_cf rx_i[RADC_V2_NS * RADC_V2_SYM_LEN];
    radc_cf rx_phase;
    radc_cf rx_phase_vec[RADC_V2_SYM_LEN];
    radc_cf rx_sym_td[RADC_V2_M];
    float   z_hat_cur[RADC_V2_LATENT_DIM];

    /* EOO. */
    float eoo_smooth, eoo_corr;
    int   eoo_count;

    /* Last winning latent + status. */
    float az_hat[RADC_V2_LATENT_DIM];
    int   have_az_hat;
    float snr_est_db;
    int   eoo_detected;     /* set on the call that detects EOO (cleared each call) */
    float data_symbol;      /* last received BPSK aux data symbol (soft decision, +/-1 range) */

    /* Wrong-carrier detector. The CP autocorrelation frequency estimate only
       covers +/-Fs/(2M) (+/-31.25 Hz); a larger offset aliases by one carrier
       (62.5 Hz) and the receiver would sync and decode garbled speech. */
    float   fc;             /* centre of the carriers (Hz) */
    float   rho;            /* frame-to-frame correlation over the last WK_N symbols */
    float   rho_sync;       /* smoothed rho while in sync */
    int     wrong_k;        /* rho says the carriers are misaligned */
    int     n_veto;         /* acquisitions vetoed */
    int     n_wk_drop;      /* syncs dropped by the in-sync check */
    int     n_nonfinite;    /* input blocks discarded as non-finite (NaN/Inf) */
    radc_cf dir_Q;          /* mistune direction evidence */
    int     dir_n;
    int     dir_last;       /* symbol of the last veto or in-sync drop */
    float   dir_slope;
    int     mistune;        /* +1 signal too high in frequency, -1 too low, 0 none */
    radc_cf wk_buf[RADC_V2_WK_BUF_SIZE];

    int   nin;
} rade_rx_v2_state;

int   rade_rx_v2_init(rade_rx_v2_state *rx, int agc, int bpf_en);
int   rade_rx_v2_nin(const rade_rx_v2_state *rx);
int   rade_rx_v2_nin_max(const rade_rx_v2_state *rx);          /* sym_len + sym_len/4 */
int   rade_rx_v2_n_features_out(const rade_rx_v2_state *rx);   /* frames_per_step * num_features */
float rade_rx_v2_freq_offset(const rade_rx_v2_state *rx);

/* Process one symbol (rade_rx_v2_nin() complex samples). Returns the number of
   decoded feature vectors written to features_out (0, or frames_per_step). */
int   rade_rx_v2_process(rade_rx_v2_state *rx, float *features_out, const radc_cf *rx_in);

int   rade_rx_v2_sync(const rade_rx_v2_state *rx);
float rade_rx_v2_snrdB(const rade_rx_v2_state *rx);

/* Last received BPSK aux data symbol (soft decision), valid after
   rade_rx_v2_process() returns > 0. */
float rade_rx_v2_get_data_symbol(const rade_rx_v2_state *rx);

/* Tx/Rx sample clock offset (ppm) from the PI timing loop, positive when the Rx
   clock is faster. Settles ~30 s after acquisition, held after loss of sync,
   reset on the next acquisition. 0 when the IIR loop is selected. */
float rade_rx_v2_clock_offset_ppm(const rade_rx_v2_state *rx);

/* Tuning indicator: +1 the received signal is too high in audio frequency, -1
   too low, 0 no indication. Only non-zero while acquisition is being prevented
   because the offset is outside the +/-31.25 Hz capture range. */
int   rade_rx_v2_mistune(const rade_rx_v2_state *rx);

#endif /* RADC_RX_V2_H */
