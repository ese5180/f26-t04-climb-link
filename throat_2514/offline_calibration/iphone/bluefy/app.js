'use strict';
const service='6e400001-b5a3-f393-e0a9-e50e24dcca9e';
const words=['LOWER','STOP','TAKE','BEGIN'];
const $=id=>document.getElementById(id);
let device, writer, reader, buffer='', session=0, connecting=false, phase='off', total=null;
function button(label, fn, secondary=false){
  const b=document.createElement('button'); b.textContent=label;
  if(secondary)b.className='secondary';
  b.onclick=fn; $('actions').append(b);
}
function view(state,title,hint,n=null,resume=false){
  phase=state;total=n;
  $('title').textContent=title;$('hint').textContent=hint;
  $('meter').hidden=n===null;
  if(n!==null){$('count').textContent='Saved '+n+' / 24';$('bar').value=n}
  $('actions').replaceChildren();
  if(state==='off'){button('Connect to CLIMBER',connect);return}
  if(state==='connecting'){button('Cancel connection',()=>closeLink());return}
  if(['empty','ready','retry'].includes(state))button(state==='ready'?'Recalibrate':'Start calibration',()=>send('START'));
  if(resume)button('Resume calibration',()=>send('GO'));
  if(state==='active')button('Cancel calibration',()=>send('CANCEL'),true);
  button('Refresh status',()=>send('STATUS'),true);
  button(state==='ready'?'Disconnect and switch to BELAYER':'Disconnect',()=>closeLink(),true);
}
function line(s){
  if(s==='START to recalibrate.')return;
  $('notice').textContent='';
  if(s.startsWith('NOT Calibrated.'))return view('empty','Ready to calibrate','Fit the throat sensor. Say each of the four words six times, once per prompt.',0);
  const ready=/^Ready\. Last Command: (LOWER|STOP|TAKE|BEGIN|UNKNOWN|none)\.( START to recalibrate\.)?$/.exec(s);
  if(ready)return view('ready','Ready',ready[1]==='none'?'Your helmet is calibrated.':'Last command: '+ready[1],24);
  if(s==='Stay quiet.')return view('active','Stay quiet','Wait for the word to appear.',total);
  const say=/^Say (LOWER|STOP|TAKE|BEGIN) once now \(([1-6])\/6\)$/i.exec(s);
  if(say)return view('active',say[1],'Say it once now. Sample '+say[2]+' of 6',6*words.indexOf(say[1])+Number(say[2])-1);
  const guide=/^(?:(No word; try again\. |Sample not counted\. )?Saved (\d+)\/24\. |(LOWER|STOP|TAKE|BEGIN) complete\. )Next: (LOWER|STOP|TAKE|BEGIN) \(([1-6])\/6\)\.( Send GO\.)?$/.exec(s);
  if(guide){
    const n=6*words.indexOf(guide[4])+Number(guide[5])-1;
    if((guide[2]===undefined||Number(guide[2])===n)&&(!guide[3]||words.indexOf(guide[3])+1===words.indexOf(guide[4])))
      return view('active',guide[1]?'Try that sample again':guide[3]?guide[3]+' complete':'Saved '+n+'/24','Next: '+guide[4]+' ('+guide[5]+'/6). Wait for the prompt.',n,!!guide[6]);
  }
  if(s.startsWith('Error:'))return view(s.includes('send START to retry')?'retry':'fault','Helmet error',s);
  view('waiting','Waiting for status','Tap Refresh status to check your helmet.');
}
function notification(e){
  if(e.target!==reader)return;
  const v=e.target.value;
  buffer+=String.fromCharCode(...new Uint8Array(v.buffer,v.byteOffset,v.byteLength));
  let i;while((i=buffer.indexOf('\n'))>=0){const s=buffer.slice(0,i).trim();buffer=buffer.slice(i+1);if(s)line(s)}
  if(buffer.length>512){buffer='';line('')}
}
function closeLink(message){
  const done=phase==='ready';
  session++;connecting=false;
  if(reader)reader.removeEventListener('characteristicvaluechanged',notification);
  if(device){device.removeEventListener('gattserverdisconnected',lost);device.gatt.disconnect()}
  device=writer=reader=null;buffer='';$('link').textContent='Phone disconnected';
  view('off','Connect your helmet',message||(done?'Phone disconnected. Check BELAYER for the helmet connection.':'Select a CLIMBER in calibration mode.'));
}
function lost(){closeLink('Bluetooth disconnected. Reconnect to read your helmet’s status.')}
async function send(command){
  const w=writer;if(!w)return;
  try{
    const data=Uint8Array.from(command,c=>c.charCodeAt(0));
    if(w.writeValueWithResponse)await w.writeValueWithResponse(data);else await w.writeValue(data);
  }catch(e){if(w===writer)$('notice').textContent='Couldn’t send the command. Refresh status or reconnect.'}
}
async function connect(){
  if(connecting)return;
  if(!navigator.bluetooth){$('notice').textContent='Open this page in Bluefy to use Bluetooth.';return}
  const id=++session;connecting=true;
  $('notice').textContent='';view('connecting','Connecting','Select CLIMBER.');
  try{
    const d=await navigator.bluetooth.requestDevice({filters:[{name:'CLIMBER',services:[service]}]});
    if(id!==session)return;
    device=d;d.addEventListener('gattserverdisconnected',lost);
    const g=await d.gatt.connect();if(id!==session){if(device!==d)d.gatt.disconnect();return}
    const s=await g.getPrimaryService(service);
    const w=await s.getCharacteristic(service.replace('0001-','0002-'));
    const r=await s.getCharacteristic(service.replace('0001-','0003-'));
    if(id!==session)return;
    reader=r;writer=w;r.addEventListener('characteristicvaluechanged',notification);
    $('link').textContent='CLIMBER · Connected';view('waiting','Reading status','Waiting for your helmet…');
    await r.startNotifications();if(id===session){connecting=false;await send('STATUS')}
  }catch(e){if(id===session)closeLink('Couldn’t connect. Check Bluetooth permission and make sure CLIMBER is in calibration mode.')}
}
view('off','Connect your helmet','Power on CLIMBER and put it in phone calibration mode.');
(async()=>{
  const status=$('offline');
  if(!window.isSecureContext){status.textContent='Offline E1 · HTTPS required';return}
  if(!('serviceWorker' in navigator)){status.textContent='Offline E2 · Browser can’t save this page offline';return}
  let timer;
  try{
    const registration=await navigator.serviceWorker.register('./sw.js');
    const installing=registration.installing;
    await Promise.race([navigator.serviceWorker.ready,new Promise((_,reject)=>{
      timer=setTimeout(()=>reject(new Error('Activation timed out')),15000);
      if(installing)installing.addEventListener('statechange',()=>{
        if(installing.state==='redundant')reject(new Error('Installation failed'));
      });
    })]);
    const cache=await caches.open('climblink-calibration:'+registration.scope+':3');
    if(!await cache.match(registration.scope)||!await cache.match(new URL('app.js',registration.scope).href))
      throw new Error('Page files not yet cached');
    status.textContent='Saved for offline use';
  }catch(e){status.textContent='Offline E3 · '+(e.message||e.name||'Registration failed')}
  finally{clearTimeout(timer)}
})();
