/* Writes stream.h264 to stdout: High 10, 32x32, one IDR slice, CAVLC.
 * Three I_PCM macroblocks, then an Intra16x16 plane one with no residual. */
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>

typedef struct {
    uint8_t *buf;
    size_t   cap, nbytes;
    int      nbits;
    uint8_t  cur;
} BW;

static void bw_init(BW *b)
{
    b->cap = 4096; b->buf = malloc(b->cap);
    b->nbytes = 0; b->nbits = 0; b->cur = 0;
}

static void bw_bit(BW *b, int v)
{
    b->cur |= (v & 1) << (7 - b->nbits);
    if (++b->nbits < 8)
        return;
    if (b->nbytes + 1 > b->cap) { b->cap *= 2; b->buf = realloc(b->buf, b->cap); }
    b->buf[b->nbytes++] = b->cur; b->cur = 0; b->nbits = 0;
}

static void bw_u(BW *b, uint32_t val, int n)
{
    for (int i = n - 1; i >= 0; i--) bw_bit(b, (val >> i) & 1);
}

static void bw_ue(BW *b, uint32_t v)
{
    uint32_t x = v + 1;
    int len = 0;
    while ((1u << len) <= x) len++;
    for (int i = 0; i < len - 1; i++) bw_bit(b, 0);
    for (int i = len - 1; i >= 0; i--) bw_bit(b, (x >> i) & 1);
}

static void bw_se(BW *b, int v)
{
    bw_ue(b, v <= 0 ? (uint32_t)(-2 * v) : (uint32_t)(2 * v - 1));
}

static void bw_align(BW *b) { while (b->nbits) bw_bit(b, 0); }

static void trailing(BW *b) { bw_bit(b, 1); bw_align(b); }

static void emit_nal(FILE *f, int nal_ref_idc, int nal_type,
                     const uint8_t *rbsp, size_t n)
{
    static const uint8_t sc[4] = {0, 0, 0, 1};
    int zeros = 0;
    fwrite(sc, 1, 4, f);
    fputc((nal_ref_idc << 5) | nal_type, f);
    for (size_t i = 0; i < n; i++) {
        uint8_t c = rbsp[i];
        if (zeros >= 2 && c <= 3) { fputc(0x03, f); zeros = 0; }
        fputc(c, f);
        zeros = (c == 0) ? zeros + 1 : 0;
    }
}

int main(void)
{
    BW sps, pps, sl;

    bw_init(&sps);
    bw_u(&sps, 110, 8);          /* profile_idc, High 10 */
    bw_u(&sps, 0, 8);            /* constraint flags */
    bw_u(&sps, 30, 8);           /* level_idc */
    bw_ue(&sps, 0);              /* seq_parameter_set_id */
    bw_ue(&sps, 1);              /* chroma_format_idc */
    bw_ue(&sps, 2);              /* bit_depth_luma_minus8 */
    bw_ue(&sps, 2);              /* bit_depth_chroma_minus8 */
    bw_u(&sps, 0, 1);            /* qpprime_y_zero_transform_bypass_flag */
    bw_u(&sps, 0, 1);            /* seq_scaling_matrix_present_flag */
    bw_ue(&sps, 0);              /* log2_max_frame_num_minus4 */
    bw_ue(&sps, 0);              /* pic_order_cnt_type */
    bw_ue(&sps, 0);              /* log2_max_pic_order_cnt_lsb_minus4 */
    bw_ue(&sps, 1);              /* max_num_ref_frames */
    bw_u(&sps, 0, 1);            /* gaps_in_frame_num_value_allowed_flag */
    bw_ue(&sps, 1);              /* pic_width_in_mbs_minus1 */
    bw_ue(&sps, 1);              /* pic_height_in_map_units_minus1 */
    bw_u(&sps, 1, 1);            /* frame_mbs_only_flag */
    bw_u(&sps, 1, 1);            /* direct_8x8_inference_flag */
    bw_u(&sps, 0, 1);            /* frame_cropping_flag */
    bw_u(&sps, 0, 1);            /* vui_parameters_present_flag */
    trailing(&sps);

    bw_init(&pps);
    bw_ue(&pps, 0);              /* pic_parameter_set_id */
    bw_ue(&pps, 0);              /* seq_parameter_set_id */
    bw_u(&pps, 0, 1);            /* entropy_coding_mode_flag */
    bw_u(&pps, 0, 1);            /* bottom_field_pic_order_in_frame_present_flag */
    bw_ue(&pps, 0);              /* num_slice_groups_minus1 */
    bw_ue(&pps, 0);              /* num_ref_idx_l0_default_active_minus1 */
    bw_ue(&pps, 0);              /* num_ref_idx_l1_default_active_minus1 */
    bw_u(&pps, 0, 1);            /* weighted_pred_flag */
    bw_u(&pps, 0, 2);            /* weighted_bipred_idc */
    bw_se(&pps, 0);              /* pic_init_qp_minus26 */
    bw_se(&pps, 0);              /* pic_init_qs_minus26 */
    bw_se(&pps, 0);              /* chroma_qp_index_offset */
    bw_u(&pps, 0, 1);            /* deblocking_filter_control_present_flag */
    bw_u(&pps, 0, 1);            /* constrained_intra_pred_flag */
    bw_u(&pps, 0, 1);            /* redundant_pic_cnt_present_flag */
    trailing(&pps);

    bw_init(&sl);
    bw_ue(&sl, 0);               /* first_mb_in_slice */
    bw_ue(&sl, 7);               /* slice_type, I */
    bw_ue(&sl, 0);               /* pic_parameter_set_id */
    bw_u(&sl, 0, 4);             /* frame_num */
    bw_ue(&sl, 0);               /* idr_pic_id */
    bw_u(&sl, 0, 4);             /* pic_order_cnt_lsb */
    bw_u(&sl, 0, 1);             /* no_output_of_prior_pics_flag */
    bw_u(&sl, 0, 1);             /* long_term_reference_flag */
    bw_se(&sl, 0);               /* slice_qp_delta */

    /* I_PCM above-left, above and left of the plane macroblock */
    for (int m = 0; m < 3; m++) {
        bw_ue(&sl, 25);          /* mb_type, I_PCM */
        bw_align(&sl);
        for (int i = 0; i < 256; i++) {
            int x = i % 16, y = i / 16;
            int top  = m == 1 && y == 15 && x >= 8;
            int left = m == 2 && x == 15 && y >= 8;
            bw_u(&sl, top || left ? 1023 : 0, 10);
        }
        for (int i = 0; i < 128; i++)
            bw_u(&sl, 0, 10);
    }

    bw_ue(&sl, 4);               /* mb_type, I_16x16 plane, no coded blocks */
    bw_ue(&sl, 0);               /* intra_chroma_pred_mode, DC */
    bw_se(&sl, 0);               /* mb_qp_delta */
    bw_u(&sl, 3, 6);             /* coeff_token for nC = 16, no coefficients */
    trailing(&sl);

    emit_nal(stdout, 3, 7, sps.buf, sps.nbytes);
    emit_nal(stdout, 3, 8, pps.buf, pps.nbytes);
    emit_nal(stdout, 3, 5, sl.buf,  sl.nbytes);
    return 0;
}
