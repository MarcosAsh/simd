#ifdef REFERENCE
#define filter3_u8 ref_filter3_u8
#define alpha_blend_u8 ref_alpha_blend_u8
#define alpha_blend_shift255_u8 ref_alpha_blend_shift255_u8
#define alpha_blend_shift_u8 ref_alpha_blend_shift_u8
#define avg4_round_u8 ref_avg4_round_u8
#endif

#include "../../../corpus/kernels/filter3_u8.c"
#include "../../../corpus/kernels/alpha_blend_u8.c"
#include "../../../corpus/kernels/alpha_blend_shift255_u8.c"
#include "../../../corpus/kernels/alpha_blend_shift_u8.c"
#include "../../../corpus/kernels/avg4_round_u8.c"
