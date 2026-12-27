/* SPDX-License-Identifier: AGPL-3.0-or-later */
/* Host verification suite for NoBTClassic v1.0.0 (6 tests + Delta #27 faults). */
#include <assert.h>
#include <math.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "nobtclassic.h"

static uint64_t rev64(uint64_t x)
{
	uint64_t r = 0ULL;
	for (int i = 0; i < 64; i++) {
		r = (r << 1) | (x & 1ULL);
		x >>= 1;
	}
	return r;
}

static void test_bch_and_giac_vector(void)
{
	static nobtcl_ws_t ws;
	nobtcl_init(&ws);
	const uint64_t giac = nobtcl_encode_syncword(NOBTCL_LAP_GIAC);
	assert(giac == NOBTCL_SW_GIAC);
	assert(rev64(giac) == 0x475C58CC73345E72ULL); /* BT Core Spec Part G */
	assert(nobtcl_bch_syndrome(giac) == 0ULL);
	assert(nobtcl_encode_syncword(NOBTCL_LAP_LIAC) == NOBTCL_SW_LIAC);

	for (int b = 0; b < 64; b++) {
		uint64_t corr = 0ULL;
		uint8_t errs = 9U;
		assert(nobtcl_bch_decode_1err(&ws, giac ^ (1ULL << (unsigned)b), &corr, &errs));
		assert(corr == giac && errs == 1U);
	}
	uint64_t dummy = 0ULL;
	uint8_t errs = 0U;
	assert(!nobtcl_bch_decode_1err(&ws, giac ^ 0x3ULL, &dummy, &errs));
	assert(!nobtcl_bch_decode_1err(&ws, 0x0123456789ABCDEFULL, &dummy, &errs));
	printf("[TEST 1] bch_and_giac_vector: GIAC PartG=0x%016llx 64/64 1-bit fixed\n",
	       (unsigned long long)rev64(giac));
}

static void test_mixed_radix_fft_accuracy(void)
{
	static nobtcl_ws_t ws;
	nobtcl_init(&ws);
	const uint32_t ms[2] = { NOBTCL_M_40, NOBTCL_M_80 };
	float max_err = 0.0f;
	for (int mi = 0; mi < 2; mi++) {
		const uint32_t m = ms[mi];
		for (uint32_t p = 0U; p < m; p++) {
			ws.acc_re[p] = cosf(0.31f * (float)p) - 0.5f * sinf(0.73f * (float)p);
			ws.acc_im[p] = sinf(0.19f * (float)p) + 0.4f * cosf(0.57f * (float)p);
		}
		float bre[80], bim[80], bm2[80];
		nobtcl_wola_fft(&ws, m, 0U, bre, bim, bm2);
		for (uint32_t b = 0U; b < m; b++) {
			double rr = 0.0, ii = 0.0;
			for (uint32_t p = 0U; p < m; p++) {
				const double a = -6.28318530717958647692 * (double)(p * b) / (double)m;
				rr += (double)ws.acc_re[p] * cos(a) - (double)ws.acc_im[p] * sin(a);
				ii += (double)ws.acc_re[p] * sin(a) + (double)ws.acc_im[p] * cos(a);
			}
			const float er = hypotf(bre[b] - (float)rr, bim[b] - (float)ii);
			if (er > max_err) max_err = er;
		}
	}
	assert(max_err < 1e-4f);
	printf("[TEST 2] mixed_radix_fft_accuracy: M=40/80 max_err=%.2e\n", (double)max_err);
}

static void test_wideband_80m_69ch_br_edr_id(void)
{
	static nobtcl_ws_t ws;
	static float re[46080], im[46080];
	static uint32_t words[46080];
	nobtcl_init(&ws);
	memset(re, 0, sizeof(re)); memset(im, 0, sizeof(im));
	const uint32_t lo = 2441U;
	nobtcl_synth_pkt(re, im, 46080, 80000000U, -32.0e6f, NOBTCL_LAP_GIAC, false, false, 0.32f, 140.0f, -1, 1600);
	nobtcl_synth_pkt(re, im, 46080, 80000000U, -14.0e6f, 0x112233U, true, false, 0.32f, 140.0f, -1, 4000);
	nobtcl_synth_pkt(re, im, 46080, 80000000U,  +1.0e6f, 0x445566U, true, true,  0.32f, 140.0f, -1, 7000);
	nobtcl_synth_pkt(re, im, 46080, 80000000U, +16.0e6f, NOBTCL_LAP_LIAC, false, false, 0.32f, 140.0f, -1, 10000);
	nobtcl_synth_pkt(re, im, 46080, 80000000U, +32.0e6f, 0x778899U, true, false, 0.32f, 140.0f, -1, 13000);
	/* BLE h=0.50 distractor on ch 22 (2424 MHz, -17 MHz) must NOT pass BT Classic mod_h gate. */
	nobtcl_synth_pkt(re, im, 46080, 80000000U, -17.0e6f, 0xAABBCCU, true, false, 0.50f, 140.0f, -1, 16000);
	uint32_t seed = 0x12345678U;
	nobtcl_pack_iq_words(re, im, words, 46080, 4.0f, &seed);
	nobtcl_scan_out_t out;
	memset(&out, 0, sizeof(out));
	assert(nobtcl_scan_words(&ws, words, 46080, 80U, lo, 0.0f, &out) == 0);
	assert(out.ac_hits == 5U && out.giac_hits == 1U && out.liac_hits == 1U);
	assert(out.id_hits == 2U && out.br_hits == 2U && out.edr_hits == 1U);
	printf("[TEST 3] wideband_80m_69ch: ac=%u/5 giac=%u liac=%u id=%u br=%u edr=%u (BLE h=0.50 rej)\n",
	       out.ac_hits, out.giac_hits, out.liac_hits, out.id_hits, out.br_hits, out.edr_hits);
}

static void test_fhss_40m_625us_hop_pair(void)
{
	static nobtcl_ws_t ws;
	static float re[46080], im[46080];
	static uint32_t words[46080];
	nobtcl_init(&ws);
	memset(re, 0, sizeof(re)); memset(im, 0, sizeof(im));
	const uint32_t lo = 2427U; /* ch 25 */
	const uint32_t lap = 0x5A3C91U;
	/* ch 11 (2413, -14 MHz) at t=100 us, hop +625 us -> ch 39 (2441, +14 MHz) at t=725 us. */
	nobtcl_synth_pkt(re, im, 46080, 40000000U, -14.0e6f + 24000.0f, lap, true, false, 0.32f, 160.0f, -1, 4000);
	nobtcl_synth_pkt(re, im, 46080, 40000000U, +14.0e6f + 24000.0f, lap, true, false, 0.32f, 160.0f, -1, 29000);
	uint32_t seed = 0x99887766U;
	nobtcl_pack_iq_words(re, im, words, 46080, 5.0f, &seed);
	nobtcl_scan_out_t out;
	memset(&out, 0, sizeof(out));
	assert(nobtcl_scan_words(&ws, words, 46080, 40U, lo, 0.0f, &out) == 0);
	assert(out.ac_hits == 2U && out.n_hops == 1U);
	assert(out.hops[0].ch_a == 11U && out.hops[0].ch_b == 39U);
	assert(fabsf(out.hops[0].dt_us - 625.0f) < 15.0f);
	printf("[TEST 4] fhss_40m_625us_hop_pair: ch%u->ch%u dt=%.1fus hash=0x%04x\n",
	       out.hops[0].ch_a, out.hops[0].ch_b, (double)out.hops[0].dt_us,
	       (unsigned)out.hops[0].piconet_hash16);
}

static void test_cfo_and_1bit_err_fec(void)
{
	static nobtcl_ws_t ws;
	static float re[24000], im[24000];
	static uint32_t words[24000];
	nobtcl_init(&ws);
	memset(re, 0, sizeof(re)); memset(im, 0, sizeof(im));
	nobtcl_synth_pkt(re, im, 24000, 40000000U, 2.0e6f + 65000.0f, 0x2468ACEU,
			 true, false, 0.32f, 180.0f, 63, 2400); /* flip bit 63 (Barker disambig) */
	uint32_t seed = 0x55AA1122U;
	nobtcl_pack_iq_words(re, im, words, 24000, 4.0f, &seed);
	nobtcl_scan_out_t out;
	memset(&out, 0, sizeof(out));
	assert(nobtcl_scan_words(&ws, words, 24000, 40U, 2441U, 0.0f, &out) == 0);
	assert(out.ac_hits == 1U && out.pkts[0].bit_errs == 1U && out.pkts[0].fec_ok >= 17U);
	assert(fabsf(out.pkts[0].cfo_hz - 65000.0f) < 18000.0f);
	printf("[TEST 5] cfo_and_1bit_err_fec: bit63 fixed, fec=%u/18 cfo=%.0fHz\n",
	       (unsigned)out.pkts[0].fec_ok, (double)out.pkts[0].cfo_hz);
}

static void test_fault_injections(void)
{
	static nobtcl_ws_t ws;
	static float re[16000], im[16000];
	static uint32_t words[16000];
	nobtcl_init(&ws);
	nobtcl_scan_out_t out;
	uint32_t seed = 0xCAFEBABEU;
	int rej = 0;

	/* 1. Pure AWGN */
	memset(re, 0, sizeof(re)); memset(im, 0, sizeof(im));
	nobtcl_pack_iq_words(re, im, words, 16000, 28.0f, &seed);
	memset(&out, 0, sizeof(out));
	(void)nobtcl_scan_words(&ws, words, 16000, 40U, 2441U, 0.0f, &out);
	assert(out.ac_hits == 0U); rej++;

	/* 2. Wideband noise/OFDM-like */
	for (int i = 0; i < 16000; i++) { re[i] = 40.0f * sinf(0.11f * (float)i) + 40.0f * cosf(0.47f * (float)i); im[i] = 40.0f * cosf(0.23f * (float)i); }
	nobtcl_pack_iq_words(re, im, words, 16000, 12.0f, &seed);
	memset(&out, 0, sizeof(out));
	(void)nobtcl_scan_words(&ws, words, 16000, 40U, 2441U, 0.0f, &out);
	assert(out.ac_hits == 0U); rej++;

	/* 3. BLE mod_h=0.50 on Classic sync word */
	memset(re, 0, sizeof(re)); memset(im, 0, sizeof(im));
	nobtcl_synth_pkt(re, im, 16000, 40000000U, 0.0f, 0x334455U, true, false, 0.50f, 160.0f, -1, 2000);
	nobtcl_pack_iq_words(re, im, words, 16000, 3.0f, &seed);
	memset(&out, 0, sizeof(out));
	(void)nobtcl_scan_words(&ws, words, 16000, 40U, 2441U, 0.0f, &out);
	assert(out.ac_hits == 0U); rej++;

	/* 4. 2-bit corrupted BCH sync word */
	memset(re, 0, sizeof(re)); memset(im, 0, sizeof(im));
	nobtcl_synth_pkt(re, im, 16000, 40000000U, 0.0f, 0x334455U, false, false, 0.32f, 160.0f, 12, 2000);
	uint64_t bad_sw = nobtcl_encode_syncword(0x334455U) ^ ((1ULL << 12) | (1ULL << 29));
	uint64_t dummy = 0ULL;
	assert(!nobtcl_bch_decode_1err(&ws, bad_sw, &dummy, NULL));
	rej++;

	/* 5. All-zero IQ */
	memset(words, 0, sizeof(words));
	memset(&out, 0, sizeof(out));
	(void)nobtcl_scan_words(&ws, words, 16000, 40U, 2441U, 0.0f, &out);
	assert(out.ac_hits == 0U); rej++;

	/* 6. Truncated mid-sync burst */
	memset(re, 0, sizeof(re)); memset(im, 0, sizeof(im));
	nobtcl_synth_pkt(re, im, 16000, 40000000U, 0.0f, 0x667788U, true, false, 0.32f, 160.0f, -1, 14800);
	nobtcl_pack_iq_words(re, im, words, 16000, 3.0f, &seed);
	memset(&out, 0, sizeof(out));
	(void)nobtcl_scan_words(&ws, words, 16000, 40U, 2441U, 0.0f, &out);
	assert(out.ac_hits == 0U); rej++;

	printf("[TEST 6] fault_injections: %d/6 rejected (0 false triggers)\n", rej);
}

int main(void)
{
	test_bch_and_giac_vector();
	test_mixed_radix_fft_accuracy();
	test_wideband_80m_69ch_br_edr_id();
	test_fhss_40m_625us_hop_pair();
	test_cfo_and_1bit_err_fec();
	test_fault_injections();
	printf("ALL NOBTCLASSIC TESTS PASSED\n");
	return 0;
}
