/*---------------------------------------------------------------------------*\

  rade_api.h

  Library of API functions that implement the Radio Autoencoder API.

\*---------------------------------------------------------------------------*/

/*
  Copyright (C) 2024 David Rowe

  Redistribution and use in source and binary forms, with or without
  modification, are permitted provided that the following conditions
  are met:

  - Redistributions of source code must retain the above copyright
  notice, this list of conditions and the following disclaimer.

  - Redistributions in binary form must reproduce the above copyright
  notice, this list of conditions and the following disclaimer in the
  documentation and/or other materials provided with the distribution.

  THIS SOFTWARE IS PROVIDED BY THE COPYRIGHT HOLDERS AND CONTRIBUTORS
  ``AS IS'' AND ANY EXPRESS OR IMPLIED WARRANTIES, INCLUDING, BUT NOT
  LIMITED TO, THE IMPLIED WARRANTIES OF MERCHANTABILITY AND FITNESS FOR
  A PARTICULAR PURPOSE ARE DISCLAIMED.  IN NO EVENT SHALL THE FOUNDATION OR
  CONTRIBUTORS BE LIABLE FOR ANY DIRECT, INDIRECT, INCIDENTAL, SPECIAL,
  EXEMPLARY, OR CONSEQUENTIAL DAMAGES (INCLUDING, BUT NOT LIMITED TO,
  PROCUREMENT OF SUBSTITUTE GOODS OR SERVICES; LOSS OF USE, DATA, OR
  PROFITS; OR BUSINESS INTERRUPTION) HOWEVER CAUSED AND ON ANY THEORY OF
  LIABILITY, WHETHER IN CONTRACT, STRICT LIABILITY, OR TORT (INCLUDING
  NEGLIGENCE OR OTHERWISE) ARISING IN ANY WAY OUT OF THE USE OF THIS
  SOFTWARE, EVEN IF ADVISED OF THE POSSIBILITY OF SUCH DAMAGE.

*/

#ifndef __RADE_API__
#define __RADE_API__

#include <sys/types.h>

#if defined(RADE_STATIC) || defined(_MSC_VER)
/* Thetis-RADE patch (Christos Nikolaou / SV1EIA, 2026,
 * sv1eia@gmail.com): static-library build (e.g. Thetis MSVC v145):
 * no DLL import/export, no __stdcall on x64. */
#define RADE_EXPORT
#elif IS_BUILDING_RADE_API
#if _WIN32
#define RADE_EXPORT __declspec(dllexport) __stdcall
#else
#define RADE_EXPORT __attribute__((visibility("default")))
#endif // _WIN32
#else
#if _WIN32
#define RADE_EXPORT __declspec(dllimport) __stdcall
#else
#define RADE_EXPORT
#endif // _WIN32
#endif // IS_BUILDING_RADE_API

// This declares a single-precision (float) complex number

#ifndef __RADE_COMP__
#define __RADE_COMP__
typedef struct {
  float real;
  float imag;
} RADE_COMP;
#endif

/* struct rade is opaque; its internal layout (incl. tx/rx state) lives in
 * radc_internal.h, kept out of this public header. */

#ifdef __cplusplus
extern "C" {
#endif

// Sample rates used
#define RADE_MODEM_SAMPLE_RATE 8000           // modem waveform sample rate
#define RADE_SPEECH_SAMPLE_RATE 16000         // speech sample rate

// Scaling constant for int16 <-> float conversion: a nominal amplitude of 1.0 maps
// to 16384, leaving 6 dB of headroom.  Tx: int16 = Re{rade_tx() output} * scale.
// Rx: float = int16 / scale for complex IQ, int16 * 2 / scale for real-only input.
#define RADE_INT16_SCALE 16384.0f

// init rade_open() flags
#define RADE_USE_C_ENCODER 0x1
#define RADE_USE_C_DECODER 0x2
#define RADE_FOFF_TEST     0x4                // test mode used only by developers
#define RADE_VERBOSE_0     0x8                // reduce verbosity to "quiet"
#define RADE_PROTOCOL_V2   0x10               // select RADE V2 protocol (absent = V1; user-selectable)
#define RADE_NO_TX_BPF     0x80               // V2 only: disable the Tx SSB BPF (300-2700 Hz, on by default)

// Must be called BEFORE any other RADE functions as this
// initializes internal library state.
RADE_EXPORT void rade_initialize(void);

// Should be called when done with RADE.
RADE_EXPORT void rade_finalize(void);

/* Opaque handle: the layout is private (defined in radc_internal.h) so the RADE
 * V1 and V2 protocols can carry different internal state behind one type.
 * Callers only ever hold a 'struct rade *'. */
struct rade;

// note single context only in this version, one context has one Tx, and one Rx
RADE_EXPORT struct rade *rade_open(char model_file[], int flags);
RADE_EXPORT void rade_close(struct rade *r);

// Allows API users to determine if the API has changed
RADE_EXPORT int rade_version(void);

// Returns the minor API version - incremented on non-breaking additions
RADE_EXPORT int rade_version_minor(void);

// Returns the RADE protocol this handle was opened with: 1 = V1, 2 = V2.
// (Distinct from rade_version(), which is the C API version.)
RADE_EXPORT int rade_protocol(struct rade *r);

// helpers to set up arrays
RADE_EXPORT int rade_n_tx_out(struct rade *r);
RADE_EXPORT int rade_n_tx_eoo_out(struct rade *r);
RADE_EXPORT int rade_nin_max(struct rade *r);
RADE_EXPORT int rade_n_features_in_out(struct rade *r);
RADE_EXPORT int rade_n_eoo_bits(struct rade *r);

// note vocoder is not encapsulated in API in this version
// returns number of RADE_COMP samples written to tx_out[]
RADE_EXPORT int rade_tx(struct rade *r, RADE_COMP tx_out[], float features_in[]);

// Set the rade_n_eoo_bits() bits to be sent in the EOO frame, which are
// in +/- 1 float form (note NOT 1 or 0)
RADE_EXPORT void rade_tx_set_eoo_bits(struct rade *r, float eoo_bits[]);

// Maximum callsign length (not including null terminator).
// 8 characters × 7 bits = 56 bits, well within the 180 available EOO bits.
#define RADE_EOO_CALLSIGN_MAX 8

// Encode a callsign string into the EOO bits ready for transmission.
// callsign must be a null-terminated ASCII string of at most
// RADE_EOO_CALLSIGN_MAX characters.  Only the first
// RADE_EOO_CALLSIGN_MAX*7 bits of the stored EOO array are overwritten;
// remaining EOO bits are left unchanged.
RADE_EXPORT void rade_tx_set_eoo_callsign(struct rade *r, const char *callsign);

// Decode a callsign from received EOO soft-decision bits.
// eoo_bits: array of n_eoo_bits floats in +/-1 form (as returned by rade_rx()).
// callsign_out: caller-supplied buffer of at least RADE_EOO_CALLSIGN_MAX+1 bytes.
// Returns the number of characters written, not counting the null terminator.
RADE_EXPORT int rade_rx_get_eoo_callsign(const float *eoo_bits, int n_eoo_bits,
                                          char *callsign_out);

// call this for the final frame at the end of over
// returns the number of RADE_COMP samples written to tx_eoo_out[] 
RADE_EXPORT int rade_tx_eoo(struct rade *r, RADE_COMP tx_eoo_out[]);

// call me before each call to rade_rx(), provide nin samples to rx_in[]
RADE_EXPORT int rade_nin(struct rade *r);

// returns non-zero if features_out[] contains valid output. The number
// returned is the number of samples written to features_out[].  If the
// has_eoo_out is set, eoo_out[] contains End of Over soft decision bits
// from QPSK symbols in ..IQIQI... order (V1 only; pass NULL for V2).
// has_eoo_out may be NULL if not needed.  V2: a block containing NaN, Inf or
// absurdly large samples is treated as silence (a short dropout).
RADE_EXPORT int rade_rx(struct rade *r, float features_out[], int *has_eoo_out, float eoo_out[], RADE_COMP rx_in[]);

// returns non-zero if Rx is currently in sync
RADE_EXPORT int rade_sync(struct rade *r);

// returns the current frequency offset of the Rx signal ( when rade_sync()!=0 )
RADE_EXPORT float rade_freq_offset(struct rade *r);

// returns the current SNR estimate (in dB) of the Rx signal ( when rade_sync()!=0 )
RADE_EXPORT float rade_snrdB_3k_est(struct rade *r);

// V2 only: Tx/Rx sample clock offset (ppm) estimated by the Rx timing loop, positive
// when the Rx clock is faster than the Tx.  Settles ~30 s after acquisition, held
// after sync is lost, reset on the next acquisition.  Returns 0 for V1.
RADE_EXPORT float rade_clock_offset_ppm(struct rade *r);

// V2 only: tuning indicator.  The V2 receiver corrects frequency offsets within
// +/-31.25 Hz; larger offsets (up to about +/-94 Hz) are detected and the receiver
// does not sync.  While this is happening, returns +1 if the received signal is too
// high in audio frequency, -1 if too low, else 0 (no signal, in sync, or not enough
// evidence yet).  Appears ~1.5 s after the signal and is held ~2 s after the last
// failed attempt.  Returns 0 for V1.
RADE_EXPORT int rade_mistune(struct rade *r);

// V2 only: receiver diagnostics, valid after each rade_rx() call.  All 0 for V1.
struct rade_stats {
    int   sync;           // 0 = idle, 1 = sync
    float delta_hat;      // tracked timing offset (samples)
    float delta_hat_g;    // instantaneous timing offset (samples)
    float freq_offset;    // smoothed frequency offset (Hz)
    float gain;           // AGC gain applied to the current symbol
    float snr_est;        // SNR estimate (dB)
};
RADE_EXPORT void rade_get_stats(struct rade *r, struct rade_stats *stats);

// V2 only: enable/disable the input AGC (on by default, +/-20 dB range).
RADE_EXPORT void rade_rx_set_agc(struct rade *r, int enable);

// test mode: disable unsync after this many seconds (0 = disabled)
RADE_EXPORT void rade_set_disable_unsync(struct rade *r, float seconds);

// V2 only (aux text channel): set BPSK data symbol to transmit in the next modem
// frame (+1.0 or -1.0).  No-op on V1.
RADE_EXPORT void rade_tx_set_data_symbol(struct rade *r, float symbol);

// V2 only (aux text channel): last received BPSK data symbol (soft decision,
// valid after rade_rx() returns > 0).  Returns 0.0 on V1.
RADE_EXPORT float rade_rx_get_data_symbol(struct rade *r);

#ifdef __cplusplus
}
#endif

#endif  //__RADE_API__
