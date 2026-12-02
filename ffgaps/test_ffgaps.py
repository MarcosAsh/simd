import csv
import subprocess
import sys
import unittest
from pathlib import Path
from tempfile import TemporaryDirectory

from ffgaps import rank_gaps


class ScannerTest(unittest.TestCase):
    def test_macro_indices_and_audit(self):
        source = """\
typedef struct { void (*put[2][8])(void); int data[2]; } TestContext;
void ff_put_sse2(void);
#define SET(W, I) c->put[W == 8][I] = ff_put_sse2
void ff_test_init(TestContext *c, int n, int *lookup) {
    SET(16, 1 + +2 * 3);
    SET(8, 16 < 8 ? 2 : 8 == 8 ? 5 : 6);
    c->put[n == 1][2] = ff_put_sse2;
    c->put[lookup[n]][2] = ff_put_sse2;
    c->data[n] = 1;
}
"""
        with TemporaryDirectory() as tmp:
            root = Path(tmp)
            init = root / 'libavcodec/x86/test_init.c'
            init.parent.mkdir(parents=True)
            init.write_text(source)
            timings = root / 'timings.tsv'
            timings.write_text('test\tfunction\tbest_asm_isa\tratio_B\n')
            result = subprocess.run(
                [sys.executable, Path(__file__).with_name('ffgaps.py'), root,
                 '--audit', '--timings', timings, '--output', root],
                check=True, capture_output=True, text=True)
            with (root / 'gaps.tsv').open(newline='') as f:
                slots = {r['member']: r['x86']
                         for r in csv.DictReader(f, delimiter='\t')}

        self.assertEqual(slots['put[0][7]'], 'SSE2')
        self.assertEqual(slots['put[1][5]'], 'SSE2')
        unresolved = [line for line in result.stderr.splitlines()
                      if 'unresolved index' in line]
        self.assertEqual(len(unresolved), 3)
        for number in (7, 8, 9):
            self.assertTrue(any(f'test_init.c:{number}:' in line
                                for line in unresolved), unresolved)

    def test_shared_timing_symbol(self):
        qpel = ('libavcodec', 'QpelDSPContext', 'put_qpel_pixels_tab[0][0]', '')
        vc1 = ('libavcodec', 'VC1DSPContext', 'put_vc1_mspel_pixels_tab[0][0]', '')
        rows = {qpel: {'x86': {('SSE2', 'ff_copy_sse2')}},
                vc1: {'x86': {('SSE2', 'ff_copy_alias_sse2')}}}
        name = qpel[2]
        with TemporaryDirectory() as tmp:
            root = Path(tmp)
            src = root / 'tests/checkasm/qpeldsp.c'
            src.parent.mkdir(parents=True)
            src.write_text('QpelDSPContext qdsp;\n')
            timings = root / 'gap.tsv'
            timings.write_text('test\tfunction\tbest_asm_isa\tratio_B\n'
                               f'qpeldsp\t{name}\tsse2\t4\n')
            provenance = root / 'raw/provenance.tsv'
            provenance.parent.mkdir()
            provenance.write_text('test\tfunction\tsuffix\tkind\tsymbol\tsource\n'
                                  f'qpeldsp\t{name}\tsse2\tsimd\t'
                                  'ff_copy_alias_sse2\tlibavcodec/x86/fpel.asm\n')
            matches = rank_gaps(rows, timings, root)
        self.assertEqual(matches, {qpel: ('qpeldsp', name, '4')})


if __name__ == '__main__':
    unittest.main()
