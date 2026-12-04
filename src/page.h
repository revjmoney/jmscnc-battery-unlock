// JMS CNC Battery Unlock: Copyright (C) 2026 Rev. J. Money (jmscnc.com)
// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include <pgmspace.h>

// The control page. The ESP32 serves it; all decisions are made on the ESP32, not here.
const char PAGE_HTML[] PROGMEM = R"HTML(<!DOCTYPE html>
<html lang="en"><head><meta charset="utf-8">
<meta name="viewport" content="width=device-width,initial-scale=1">
<title>JMS CNC Battery Unlock</title>
<style>
:root{--amber:#ffb000;--dim:#a87400;--bg:#0b0700;--panel:#140e02;--red:#ff4a3a;--green:#7dff6a}
body{font-family:ui-monospace,Consolas,"Courier New",monospace;background:var(--bg);color:var(--amber);margin:0 auto;padding:16px;max-width:560px;text-shadow:0 0 6px rgba(255,176,0,.35)}
header{border-bottom:1px solid var(--dim);padding-bottom:10px;margin-bottom:12px}
.brand{font-size:.8em;letter-spacing:.3em;color:var(--dim)}
h1{font-size:1.35em;margin:4px 0 2px;letter-spacing:.06em}
.sub{font-size:.8em;color:var(--dim)}
.warn{background:#2a1a00;border:1px solid var(--amber);padding:10px;font-size:.85em;line-height:1.4}
button{font-family:inherit;font-size:1.05em;padding:12px 18px;margin:12px 8px 12px 0;border:1px solid var(--amber);background:var(--panel);color:var(--amber);cursor:pointer;letter-spacing:.08em}
button:disabled{border-color:#3a2a08;color:#5a4410;cursor:default}
#unlock:not(:disabled){border-color:var(--red);color:var(--red)}
table{width:100%;border-collapse:collapse;margin-top:8px;font-size:.92em}
td{padding:6px 4px;border-bottom:1px dashed #3a2a08}
td:first-child{color:var(--dim)}
.verdict{padding:10px;margin-top:12px;line-height:1.4}
.verdict ul{margin:6px 0 0;padding-left:20px}
.ok{border:1px solid var(--green);color:var(--green)}
.no{border:1px solid var(--red);color:var(--red)}
.bad{color:var(--red);font-weight:bold}
#status{margin-top:4px;color:var(--dim)}
#status:not(:empty)::after{content:"_";animation:b 1s steps(1) infinite}
@keyframes b{50%{opacity:0}}
footer{margin-top:22px;font-size:.75em;color:var(--dim);border-top:1px solid #3a2a08;padding-top:8px}
footer a{color:var(--amber)}
</style></head><body>
<header><div class="brand">JMS CNC</div><h1>BATTERY UNLOCK</h1>
<div class="sub">for Makita 18V LXT packs</div></header>
<div class="warn">A locked pack usually locked for a reason. This tool refuses packs with a low,
unbalanced or hot cell. After any unlock, do the first charge on the Makita charger, outdoors or on
a non-flammable surface, and stay with it. Use at your own risk; no warranty.</div>
<button id="read">READ BATTERY</button><button id="unlock" disabled>UNLOCK</button>
<div id="status"></div>
<div id="verdict"></div>
<table id="data"></table>
<footer>JMS CNC &middot; jmscnc.com &middot; buymeacoffee.com/revjmoney<br>
Not affiliated with or endorsed by Makita. Makita and LXT are trademarks of Makita Corporation.</footer>
<script>
const $=id=>document.getElementById(id);
const busy=t=>{$('read').disabled=!!t;if(t)$('unlock').disabled=true;$('status').textContent=t||'';};
function render(j){
  const rows=[];
  const row=(k,v,bad)=>rows.push('<tr><td>'+k+'</td><td'+(bad?' class="bad"':'')+'>'+v+'</td></tr>');
  if(!j.present){row('Battery','not detected');}
  else{
    row('Model',j.model||'unknown');
    row('State',j.locked?'LOCKED':'unlocked',j.locked);
    row('Status code','0x'+j.status_code);
    row('Charge count',j.charge_count);
    row('Capacity',Number(j.capacity_ah).toFixed(1)+' Ah');
    row('Made',j.mfg);
    if(j.have_cells){
      row('Pack voltage',(j.pack_mv/1000).toFixed(2)+' V');
      j.cells_mv.forEach((mv,i)=>row('Cell '+(i+1),(mv/1000).toFixed(3)+' V',mv<2500));
      const d=Math.max(...j.cells_mv)-Math.min(...j.cells_mv);
      row('Cell spread',(d/1000).toFixed(3)+' V',d>300);
      row('Temperature 1',j.temp1+' C',j.temp1>50);
      if(j.temp2!==null)row('Temperature 2',j.temp2+' C');
    }
    row('ROM ID',j.rom);
  }
  $('data').innerHTML=rows.join('');
  const v=$('verdict');
  if(j.result){v.className='verdict '+(j.result.unlocked?'ok':'no');v.innerHTML=j.result.text;}
  else if(j.ok){v.className='verdict ok';v.textContent='PASS: the pack passes the safety checks. Unlock is allowed.';}
  else{v.className='verdict no';v.innerHTML='<b>UNLOCK REFUSED</b><ul>'+j.reasons.map(r=>'<li>'+r+'</li>').join('')+'</ul>';}
  $('unlock').disabled=!j.ok||!!j.result;
}
async function call(url,opt,msg){
  busy(msg);
  try{const r=await fetch(url,opt);render(await r.json());}
  catch(e){$('verdict').className='verdict no';$('verdict').textContent='Lost contact with the tool: '+e;}
  busy('');
}
$('read').onclick=()=>call('/api/read',{},'Reading the battery (takes a few seconds)');
$('unlock').onclick=()=>{
  if(!confirm('Clear the lock on this pack?\n\nFirst charge: Makita charger, outdoors or on a non-flammable surface, and stay with it.'))return;
  call('/api/unlock',{method:'POST'},'Unlocking (the tool re-reads and re-checks the pack first)');
};
</script></body></html>)HTML";
