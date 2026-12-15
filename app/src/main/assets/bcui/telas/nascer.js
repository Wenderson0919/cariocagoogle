(function () {
  'use strict';
  const choices = [
    ['estacao','Estação de trem'], ['ultima','Último local'],
    ['casa','Casa/Hotel'], ['org','Base da organização'], ['familia','Casa da família']
  ];
  const html = `
<section class="cena" id="cena-nascer" data-tela="nascer">
  <div class="spawn-panel" role="dialog" aria-labelledby="spawn-title">
    <h2 id="spawn-title">Selecionar ponto de spawn</h2>
    <div id="spawn-rows" class="spawn-rows" role="group" aria-label="Pontos de spawn"></div>
    <div id="spawn-msg" class="spawn-msg" role="status" aria-live="polite"></div>
    <div class="spawn-footer"><button id="spawn-next" type="button" disabled>Próximo</button></div>
  </div>
</section>`;
  const css = `
#cena-nascer { background:transparent; align-items:center; justify-content:center; overflow:hidden; color:white; }
#cena-nascer .spawn-panel { width:min(92vw,92vh); height:76.5vh; max-height:94vh; padding:4vh; border-radius:2.7vh; background:linear-gradient(110deg,rgba(5,12,16,.96),rgba(9,61,85,.91)); display:flex; flex-direction:column; overflow:hidden; font-family:Roboto,Arial,sans-serif; }
#cena-nascer h2 { font-size:clamp(14px,3.4vh,30px); line-height:1.2; margin:0 0 2.5vh; font-weight:700; }
#cena-nascer .spawn-rows { display:flex; flex-direction:column; gap:.9vh; overflow-y:auto; min-height:0; flex:0 1 auto; scrollbar-width:none; }
#cena-nascer .spawn-rows::-webkit-scrollbar { display:none; }
#cena-nascer .spawn-row { width:100%; flex:none; min-height:7.2vh; padding:.7vh 2.2vh; border:0; border-radius:1.7vh; background:rgba(0,55,79,.78); text-align:left; color:#fff; font:500 clamp(11px,2.3vh,22px)/1.2 Roboto,Arial,sans-serif; cursor:pointer; }
#cena-nascer .spawn-row.selected { background:linear-gradient(100deg,#ffdb00,#ff9200); color:white; }
#cena-nascer .spawn-row:disabled { cursor:default; opacity:1; }
#cena-nascer .spawn-unavailable { color:#e67474; margin-left:.35em; }
#cena-nascer .spawn-msg { flex:1 1 auto; min-height:1.5vh; display:flex; align-items:center; justify-content:center; text-align:center; font-size:clamp(10px,1.9vh,17px); color:#ffda7a; }
#cena-nascer .spawn-footer { flex:none; display:flex; justify-content:center; align-items:center; }
#cena-nascer #spawn-next { min-width:25.5vh; height:9.2vh; padding:0 3vh; border:0; border-radius:999px; background:linear-gradient(100deg,#ffda00,#ff9100); color:white; font:700 clamp(12px,2.7vh,24px)/1 Roboto,Arial,sans-serif; cursor:pointer; }
#cena-nascer #spawn-next:disabled { opacity:.55; cursor:default; }
#cena-nascer button:focus-visible { outline:2px solid white; outline-offset:-2px; }
#cena-nascer button:active:not(:disabled) { filter:brightness(.92); }
`;
  let cards=[], selected=null, pending=false, ready=false, readyTimer=0, renderSeq=0;
  const el=id=>document.getElementById(id);
  const available=id=>cards.some(c=>c && c.id===id && c.livre);
  function update(){
    el('spawn-next').disabled=pending||!ready||!available(selected);
    el('spawn-rows').querySelectorAll('button').forEach(b=>{
      b.classList.toggle('selected',b.dataset.id===selected);
      b.setAttribute('aria-pressed',String(b.dataset.id===selected));
      b.disabled=pending||!ready||!available(b.dataset.id);
    });
  }
  function select(id){ if(pending||!ready||!available(id)) return; selected=id; el('spawn-msg').textContent=''; update(); }
  function confirm(){ if(pending||!ready||!available(selected)) return; pending=true; update(); bc.enviar('nascer','confirmar:'+selected); }
  function render(data){
    data=data||{}; cards=Array.isArray(data.cartoes)?data.cartoes:[]; pending=false; ready=!data.eco;
    clearTimeout(readyTimer); const seq=++renderSeq;
    if(!available(selected)) selected=available(data.padrao)?data.padrao:(choices.find(c=>available(c[0]))||[])[0]||null;
    const rows=el('spawn-rows'); rows.textContent='';
    choices.forEach(([id,label],i)=>{
      const button=document.createElement('button'); button.type='button'; button.className='spawn-row'; button.dataset.id=id;
      button.appendChild(document.createTextNode((i+1)+'. '+label));
      if(!available(id)){const span=document.createElement('span');span.className='spawn-unavailable';span.textContent='Indisponível';button.appendChild(span);}
      button.addEventListener('click',()=>select(id)); rows.appendChild(button);
    });
    el('spawn-msg').textContent=data.toast||''; update();
    if(data.eco) readyTimer=setTimeout(()=>{if(seq!==renderSeq||!el('cena-nascer').classList.contains('on'))return; if(window.BCBridge&&window.BCBridge.enviar)window.BCBridge.enviar('nascer','pronta'); else console.log('[nascer] pronta');},100);
  }
  bcRegistrarTela('nascer',html,css,render);
  el('spawn-next').addEventListener('click',confirm);
  document.addEventListener('keydown',event=>{
    if(!el('cena-nascer').classList.contains('on')||pending||!ready)return;
    const ids=choices.map(c=>c[0]).filter(available); if(!ids.length)return;
    const i=ids.indexOf(selected);
    if(event.key==='ArrowDown'||event.key==='ArrowRight'){event.preventDefault();select(ids[(i+1)%ids.length]);}
    else if(event.key==='ArrowUp'||event.key==='ArrowLeft'){event.preventDefault();select(ids[(i-1+ids.length)%ids.length]);}
    else if(event.key==='Enter'){event.preventDefault();confirm();}
  });
})();
