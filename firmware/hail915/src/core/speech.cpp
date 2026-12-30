#include "speech.h"
#include <string.h>
#include <stdlib.h>
extern "C" {
#include "../codec2/codec2.h"
}
#include "../opus/opus.h"
namespace speech {
bool Coder::begin() {
  int e = 0; if (!c2) c2 = codec2_create(CODEC2_MODE_1300); if (!enc) enc = opus_encoder_create(RATE, 1, OPUS_APPLICATION_VOIP, &e); if (!dec) dec = opus_decoder_create(RATE, 1, &e);
  if (!c2 || !enc || !dec) return false;
  OpusEncoder* o = (OpusEncoder*)enc; opus_encoder_ctl(o, OPUS_SET_BITRATE(6000)); opus_encoder_ctl(o, OPUS_SET_VBR(0)); opus_encoder_ctl(o, OPUS_SET_COMPLEXITY(1)); opus_encoder_ctl(o, OPUS_SET_SIGNAL(OPUS_SIGNAL_VOICE)); opus_encoder_ctl(o, OPUS_SET_MAX_BANDWIDTH(OPUS_BANDWIDTH_NARROWBAND));
  return true;
}
void Coder::fresh() { opus_encoder_ctl((OpusEncoder*)enc, OPUS_RESET_STATE); opus_decoder_ctl((OpusDecoder*)dec, OPUS_RESET_STATE); lost = 0; any = false; }
void Coder::encode(Quality q, const int16_t* in, uint8_t* out) {
  if (q == CLEARQ) { int n = opus_encode((OpusEncoder*)enc, in, SAMPLES[q], out, BYTES[q]); if (n < 0) n = 0; if (n < BYTES[q]) memset(out + n, 0, BYTES[q] - n); return; }
  uint8_t a[7], b[7]; codec2_encode((CODEC2*)c2, a, (short*)in); codec2_encode((CODEC2*)c2, b, (short*)in + 320);    // two times 52 bits
  memcpy(out, a, 6); out[6] = (a[6] & 0xF0) | b[0] >> 4; for (int i = 1; i < 7; i++) out[6 + i] = b[i - 1] << 4 | b[i] >> 4;
}
void Coder::decode(Quality q, const uint8_t* in, int16_t* out) {
  if (in) { lost = 0; now = q; any = true; } else lost++;
  if (!any || lost > 3) { memset(out, 0, SAMPLES[q] * 2); return; }
  if (q == CLEARQ) { int n = opus_decode((OpusDecoder*)dec, now == q ? in : nullptr, in ? BYTES[q] : 0, out, SAMPLES[q], 0); if (n < SAMPLES[q]) memset(out + (n < 0 ? 0 : n), 0, (SAMPLES[q] - (n < 0 ? 0 : n)) * 2); }
  else {
    if (in) memcpy(last, in, 13); else if (now != q) { memset(out, 0, SAMPLES[q] * 2); return; }                       // lost: once more the last sound, quieter every time
    uint8_t a[7], b[7]; memcpy(a, last, 7); a[6] &= 0xF0; for (int i = 0; i < 6; i++) b[i] = last[6 + i] << 4 | last[7 + i] >> 4; b[6] = last[12] << 4;
    if (!in) memcpy(a, b, 7);
    codec2_decode((CODEC2*)c2, out, a); codec2_decode((CODEC2*)c2, out + 320, b);
  }
  if (lost) for (int i = 0; i < SAMPLES[q]; i++) out[i] = out[i] >> lost;
}
}
