import json
import pathlib
import shutil
import subprocess
import sys
import unittest

ROOT = pathlib.Path(__file__).resolve().parent.parent


class ShareJsTest(unittest.TestCase):
    def test_header_matches_script(self):
        r = subprocess.run([sys.executable, str(ROOT / "tools" / "gen_share_js.py"), "--check"],
                           capture_output=True, text=True)
        self.assertEqual(r.returncode, 0, r.stdout)

    @unittest.skipUnless(shutil.which("node"), "needs node")
    def test_cube_conversion(self):
        js = subprocess.run([sys.executable, str(ROOT / "tools" / "gen_share_js.py"), "--print", "cube"],
                            capture_output=True, text=True, check=True).stdout
        js += """
const rows=(f)=>{let s='TITLE "t"\\nLUT_3D_SIZE 9\\n';for(let b=0;b<9;b++)for(let g=0;g<9;g++)for(let r=0;r<9;r++)s+=f(r/8,g/8,b/8).join(' ')+'\\n';return s;};
const go=f=>{const c=parseCube(rows(f)),r=convert(c,'srgb',()=>{}),e=entry(r);return [c.gray,r.mean,e.length,e[2598],r.y.every((v,i)=>!i||v>=r.y[i-1])];};
const err=t=>{try{parseCube(t);return '';}catch(x){return x.message;}};
console.log(JSON.stringify([go((r,g,b)=>[r,g,b]),go((r,g,b)=>[r**.8,g**.9*.95,b*.85+.05]),go((r,g,b)=>{const y=.3*r+.6*g+.1*b;return [y,y,y];}),
err('LUT_1D_SIZE 2'),err('LUT_3D_SIZE 2\\n0 0 0'),err(''),err(rows(()=>['x','1','1']))]));"""
        r = subprocess.run(["node", "-e", js], capture_output=True, text=True)
        self.assertEqual(r.returncode, 0, r.stderr)
        same, warm, gray, *errors = json.loads(r.stdout)
        self.assertEqual(errors, ["cube1d", "cube", "cube", "cube"])
        self.assertEqual([same[0], warm[0], gray[0]], [False, False, True])
        for look, limit in ((same, 0.6), (warm, 1.0), (gray, 2.0)):
            self.assertLess(look[1], limit)
            self.assertEqual(look[2], 2604)
            self.assertGreater(look[3], 0)
            self.assertTrue(look[4])


if __name__ == "__main__":
    unittest.main()
