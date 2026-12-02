"""Source-level oracle for whole-call disambiguation on x86-64."""
COMMON = '''
static inline int dspcc_gap(uintptr_t a, uintptr_t last_a,
                            uintptr_t b, uintptr_t last_b)
{
    uintptr_t end_a, end_b;
    if (__builtin_add_overflow(a, last_a, &end_a) ||
        __builtin_add_overflow(b, last_b, &end_b))
        return 0;
    return end_a < b || end_b < a;
}
'''

def guarded(name, body, restricted):
    prefix = ''
    if name in ('put_vp8_epel8_h6_c','tm_16x16_c'):
        prefix = COMMON
    sig = body.split('{', 1)[0].rstrip()
    slow = body.replace('static void ' + name + '(', 'static __attribute__((noinline)) void ' + name + '_slow(', 1)
    fast = restricted.replace('static void ' + name + '(', 'static __attribute__((noinline)) void ' + name + '_fast(', 1)
    if name.startswith('tm_'):
        width = int(name.split('_')[1].split('x')[0])
        args = '_dst, stride, _left, _top'
        guard = f'''
    uintptr_t d = (uintptr_t)_dst, t = (uintptr_t)_top;
    if ((uintptr_t)stride <= 65535 && t >= 1) {{
        uintptr_t last = {width - 1} * (uintptr_t)stride + {width - 1};
        if (dspcc_gap(d, last, t - 1, {width}) &&
            dspcc_gap(d, last, (uintptr_t)_left, {width - 1}))
            return {name}_fast({args});
    }}
'''
    else:
        horizontal = '_h6' in name
        halo = '2' if horizontal else '2 * ss'
        src_last = '(h - 1) * ss + 12' if horizontal else '(h + 4) * ss + 7'
        args = 'dst, dststride, src, srcstride, h, mx, my'
        guard = f'''
    uintptr_t d = (uintptr_t)dst, s = (uintptr_t)src;
    uintptr_t ds = (uintptr_t)dststride, ss = (uintptr_t)srcstride;
    if (h > 0 && h <= 65535 && ds <= 65535 && ss <= 65535 &&
        s >= {halo} &&
        dspcc_gap(d, (h - 1) * ds + 7, s - {halo}, {src_last}))
        return {name}_fast({args});
'''
    return prefix + slow + '\n' + fast + '\n' + sig + '\n{' + guard + f'    {name}_slow({args});\n}}\n'
