"""Build site/demo/index.html: the real control page from src/page.h, with the ESP32 replaced by
fake battery data. Used for the README screenshots and the live demo on the project site.

    python tools/make_demo.py

Scenarios (?s=...): pass (default), refused, unlocked. Add &shot=1 to hide the demo banner.
"""
import json
import pathlib
import re

ROOT = pathlib.Path(__file__).resolve().parent.parent

BASE = {
    "present": True, "model": "BL1850B", "f0513": False, "locked": True,
    "status_code": "0C", "charge_count": 212, "capacity_ah": 5.0, "mfg": "2021-06-15",
    "rom": "15 06 0F 3A 91 22 07 4B", "msg": " ".join(["00"] * 32), "have_cells": True,
    "pack_mv": 18610, "cells_mv": [3721, 3722, 3719, 3724, 3720], "temp1": 22.5, "temp2": 23.1,
}

SCENARIOS = {
    "pass": dict(BASE, ok=True, reasons=[]),
    "refused": dict(
        BASE, ok=False, pack_mv=17080, cells_mv=[3712, 3708, 2214, 3715, 3711],
        reasons=[
            "Lowest cell is 2.21 V, under 2.50 V. A cell this low may be damaged inside. "
            "Do not use; recycle the pack.",
            "Cells are 1.50 V apart (limit 0.30 V). One cell is weak or failing. "
            "Do not use; recycle the pack.",
        ]),
    "unlocked": dict(
        BASE, ok=False, locked=False, reasons=["The pack is not locked; there is nothing to clear."],
        result={"unlocked": True, "text": "Lock cleared. First charge: Makita charger, outdoors "
                "or on a non-flammable surface, and stay with it."}),
}

DEMO_JS = """
<script>
(function(){
  const S=%s;
  const q=new URLSearchParams(location.search);
  const s=S[q.get('s')]?q.get('s'):'pass';
  if(!q.get('shot')){
    const b=document.createElement('div');
    b.className='warn';b.style.marginBottom='12px';
    b.innerHTML='DEMO: fake battery data, no hardware. Try: <a style="color:inherit" href="?s=pass">pass</a> &middot; <a style="color:inherit" href="?s=refused">refused</a> &middot; <a style="color:inherit" href="?s=unlocked">unlocked</a>';
    document.body.insertBefore(b,document.body.children[1]);
  }
  window.fetch=(url,opt)=>new Promise(r=>setTimeout(()=>{
    let j=S[s];
    if(url==='/api/unlock')j=S.unlocked;
    r({json:()=>Promise.resolve(j)});
  },400));
  window.confirm=()=>true;
  if(s==='unlocked')render(S.unlocked);else document.getElementById('read').click();
})();
</script>
"""


def main():
    src = (ROOT / "src" / "page.h").read_text(encoding="utf-8")
    html = re.search(r'R"HTML\((.*)\)HTML"', src, re.S).group(1)
    html = html.replace("</body>", DEMO_JS % json.dumps(SCENARIOS) + "</body>")
    out = ROOT / "site" / "demo" / "index.html"
    out.parent.mkdir(parents=True, exist_ok=True)
    out.write_text(html, encoding="utf-8")
    print("wrote", out)


if __name__ == "__main__":
    main()
