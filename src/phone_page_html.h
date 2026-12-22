// ghwor - the phone page itself (src/phone_server.cpp serves it at "/"). Names come from the songs' files: only textContent.
#pragma once

#include <string_view>

namespace ghwor::phone {

inline constexpr std::string_view kPhonePage = R"html(<!DOCTYPE html>
<html lang="en"><head><meta charset="utf-8">
<meta name="viewport" content="width=device-width,initial-scale=1,viewport-fit=cover">
<meta name="theme-color" content="#121216"><title>Guitar Hero songs</title>
<style>
:root{color-scheme:dark;--bg:#121216;--card:#1d1d24;--line:#30303a;--text:#f3f2ee;--dim:#a5a4ae;--go:#3ecf5b;--warn:#f5c33b;--bad:#ff6b62}
*{box-sizing:border-box}
[hidden]{display:none!important}
body{margin:0;background:var(--bg);color:var(--text);font:16px/1.35 system-ui,-apple-system,Roboto,sans-serif}
button,input,select{font:inherit;color:inherit}
button{cursor:pointer}
:focus-visible{outline:3px solid var(--warn);outline-offset:2px}
main{max-width:720px;margin:0 auto;padding:0 16px calc(32px + env(safe-area-inset-bottom))}
header{position:sticky;top:0;background:var(--bg);padding:calc(12px + env(safe-area-inset-top)) 0 10px;border-bottom:1px solid var(--line);z-index:1}
#now{display:flex;gap:10px;align-items:center;min-height:44px}
#dot{flex:none;width:10px;height:10px;border-radius:50%;background:var(--dim)}
#dot.go{background:var(--go)}#dot.warn{background:var(--warn)}#dot.bad{background:var(--bad)}
#now b,#now span,.song b,.song span{display:block;overflow:hidden;text-overflow:ellipsis;white-space:nowrap}
#now div,.song div{min-width:0;flex:1}
#now span,.song span,#count{color:var(--dim);font-size:14px}
.tools{display:flex;gap:8px;margin-top:8px}
input,select{height:48px;border:1px solid var(--line);border-radius:10px;background:var(--card);padding:0 12px;min-width:0}
#find{flex:1}
#count{margin:12px 0 4px}
ul{list-style:none;margin:0;padding:0}
.song{display:flex;gap:12px;align-items:center;padding:8px 0;border-bottom:1px solid var(--line)}
.song button,#more,#enter{min-height:44px;padding:0 18px;border:0;border-radius:10px;background:var(--go);color:#08240f;font-weight:700}
.song button:disabled{background:var(--card);color:var(--dim)}
#more{display:block;width:100%;margin-top:16px;background:var(--card);color:var(--text)}
#lock{max-width:340px;margin:18vh auto 0;text-align:center}
#lock h1{font-size:24px;margin:0 0 8px}#lock p{color:var(--dim)}
#pin{width:100%;height:60px;font-size:28px;letter-spacing:.3em;text-align:center;margin-bottom:12px}
#enter{width:100%;min-height:52px}
#wrong{color:var(--bad);min-height:1.4em}
</style></head><body><main>
<form id="lock" hidden><h1>Guitar Hero songs</h1><p>Enter the 6-digit PIN that the TV shows in the song list.</p>
<input id="pin" inputmode="numeric" autocomplete="off" maxlength="6" aria-label="PIN"><button id="enter">Open</button><p id="wrong" role="alert"></p></form>
<div id="app" hidden><header><div id="now" role="status"><i id="dot"></i><div><b id="line1"></b><span id="line2"></span></div></div>
<div class="tools"><input id="find" type="search" placeholder="Search songs" aria-label="Search songs" autocomplete="off">
<select id="sort" aria-label="Sort by"><option value="1">Title</option><option value="2">Artist</option></select></div></header>
<p id="count"></p><ul id="songs"></ul><button id="more" hidden>Show more</button></div>
</main><script>
'use strict';
const $=id=>document.getElementById(id),PAGE=100;
let pin='',songs=[],revision=-1,state=null,shown=PAGE,note='',noteUntil=0,timer=0,busy=false;
try{pin=localStorage.getItem('pin')||''}catch(e){}
const fold=s=>s.normalize('NFD').replace(/[\u0300-\u036f]/g,'').toLowerCase();
function lock(text){clearTimeout(timer);pin='';try{localStorage.removeItem('pin')}catch(e){}$('app').hidden=true;$('lock').hidden=false;$('wrong').textContent=text||'';$('pin').value='';$('pin').focus()}
async function call(path,post){
  const c=new AbortController(),t=setTimeout(()=>c.abort(),8000);
  try{const r=await fetch('/api/'+path,{method:post?'POST':'GET',headers:{'X-Pin':pin},signal:c.signal});return{status:r.status,body:await r.json()}}
  finally{clearTimeout(t)}
}
function refused(r){
  if(r.status===401){lock(r.body.error==='wrong'?'That PIN is not right.':'');return true}
  if(r.status===429){if($('app').hidden)lock('Too many wrong PINs. Try again in one minute.');else throw 0;return true}
  return false}
function status(){
  let a,b,c;
  if(!state){a='No answer from the game';b='Check that the game is running.';c='bad'}
  else if(state.title){a=state.title;b='Playing now'+(state.artist?' \u00b7 '+state.artist:'');c='go'}
  else if(state.list){a='Ready';b='Choose a song.';c='go'}
  else{a='Song list is closed';b='Open the Quickplay song list on the TV.';c='warn'}
  if(note&&Date.now()<noteUntil)b=note;
  $('line1').textContent=a;$('line2').textContent=b;$('dot').className=c;
  const ok=!!state&&state.list&&!busy;
  document.querySelectorAll('.song button').forEach(x=>x.disabled=!ok)}
function say(t){note=t;noteUntil=Date.now()+6000;status()}
function draw(){
  const words=fold($('find').value).split(/\s+/).filter(Boolean),by=+$('sort').value;
  const found=songs.filter(s=>words.every(w=>s.key.includes(w))).sort((x,y)=>x[by].localeCompare(y[by])||x[1].localeCompare(y[1]));
  $('count').textContent=songs.length?found.length+(found.length===1?' song':' songs'):'The game has not sent its songs yet. Open the Quickplay song list on the TV.';
  $('songs').replaceChildren(...found.slice(0,shown).map(s=>{
    const li=document.createElement('li'),d=document.createElement('div'),b=document.createElement('b'),p=document.createElement('span'),go=document.createElement('button');
    li.className='song';b.textContent=s[1];p.textContent=[s[2],s[3]].filter(Boolean).join(' \u00b7 ');go.textContent='Play';go.setAttribute('aria-label','Play '+s[1]);go.onclick=()=>play(s);
    d.append(b,p);li.append(d,go);return li}));
  $('more').hidden=found.length<=shown;status()}
async function play(s){
  if(busy)return;busy=true;status();
  try{const r=await call('play/'+s[0],true);
    if(refused(r))return;
    say(r.status===200?'Starting '+s[1]:r.status===409?'Open the Quickplay song list on the TV first.':'The game did not take this song.')}
  catch(e){say('No answer from the game.')}
  finally{busy=false;status()}}
async function tick(){
  clearTimeout(timer);
  try{let r=await call('state');
    if(refused(r))return;
    state=r.body;$('lock').hidden=true;$('app').hidden=false;
    if(state.revision!==revision){r=await call('songs');if(refused(r))return;
      revision=r.body.revision;songs=r.body.songs.map(s=>{s.key=fold(s.slice(1).join(' '));return s});draw()}
    status()}
  catch(e){state=null;$('lock').hidden=true;$('app').hidden=false;if(!songs.length)draw();status()}
  timer=setTimeout(tick,document.hidden?15000:2000)}
$('lock').onsubmit=e=>{e.preventDefault();pin=$('pin').value.trim();if(!/^\d{6}$/.test(pin)){$('wrong').textContent='The PIN has 6 digits.';return}
  try{localStorage.setItem('pin',pin)}catch(x){}revision=-1;tick()};
$('find').oninput=$('sort').onchange=()=>{shown=PAGE;draw()};
$('more').onclick=()=>{shown+=PAGE;draw()};
document.onvisibilitychange=()=>{if(!document.hidden&&pin)tick()};
if(pin)tick();else lock();
</script></body></html>
)html";

}  // namespace ghwor::phone
