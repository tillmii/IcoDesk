export function trialEntry(pkg){
  return {name:'m-trial',moduleId:pkg.id,enabled:true,config:JSON.parse(JSON.stringify(pkg.config)),
    ...(pkg.revision?{revision:pkg.revision}:{})}
}

// Serialize edits and renewals so slow requests cannot reorder settings or reopen a trial.
export function trialSession(headers,onError,request=fetch,onChangeStatus=()=>{}){
  const id=Array.from(crypto.getRandomValues(new Uint8Array(16)),b=>b.toString(16).padStart(2,'0')).join('')
  let started=false,closed=false,sending=false,pending,heartbeat,debounce
  let released
  const stopped=new Promise(resolve=>{released=resolve})
  const release=()=>post('stop').catch(()=>{}).then(released)
  async function post(action,entry){
    const res=await request('/api/trial',{method:'POST',headers:{...headers,'Content-Type':'application/json'},
      body:JSON.stringify({id,action,entry}),keepalive:action==='stop',signal:AbortSignal.timeout(3500)})
    if(!res.ok)throw Error(String(res.status))
  }
  async function flush(){
    if(closed||sending)return
    clearTimeout(debounce)
    debounce=null
    sending=true
    const entry=pending
    pending=undefined
    try{
      const action=!started?'start':entry?'change':'renew'
      try{
        await post(action,entry)
      }catch(e){
        // A lost response must not start a second lease or retry invalid JSON.
        if(!closed&&action==='change'&&['400','413','422'].includes(e.message)){
          onChangeStatus(e.message==='413'?'Entwurf zu groß. Letzter Stand bleibt auf dem Gerät.':
            'Änderung abgelehnt. Letzter Stand bleibt auf dem Gerät.')
          return
        }
        if(closed||!started||/^4\d\d$/.test(e.message))throw e
        if(pending)return
        await post(action,entry)
      }
      started=true
      if(action==='change'&&!closed)onChangeStatus('')
    }catch(e){
      if(!closed)onError(e.message==='409'?'Vorschau belegt oder Sitzung beendet.':
        e.message==='400'||e.message==='413'?'Der IcoDesk hat den Entwurf abgelehnt.':
        'Verbindung zur Vorschau unterbrochen.')
    }finally{
      sending=false
      if(closed)release()
      else if(pending)await flush()
    }
  }
  return {
    start(entry){
      pending=JSON.parse(JSON.stringify(entry))
      heartbeat=setInterval(flush,1800)
      return flush()
    },
    change(entry){
      pending=entry?JSON.parse(JSON.stringify(entry)):undefined
      clearTimeout(debounce)
      if(entry)debounce=setTimeout(flush,200)
    },
    stop(){
      if(closed)return stopped
      closed=true
      clearInterval(heartbeat)
      clearTimeout(debounce)
      if(!sending)release()
      return stopped
    }
  }
}
