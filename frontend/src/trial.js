export function trialEntry(pkg){
  return {name:'m-trial',moduleId:pkg.id,enabled:true,config:JSON.parse(JSON.stringify(pkg.config)),
    ...(pkg.revision?{revision:pkg.revision}:{})}
}

// Serialize edits and renewals so slow requests cannot reorder settings or reopen a trial.
export function trialSession(headers,onError,request=fetch){
  const id=Array.from(crypto.getRandomValues(new Uint8Array(16)),b=>b.toString(16).padStart(2,'0')).join('')
  let started=false,closed=false,sending=false,pending,heartbeat,debounce
  async function post(action,entry){
    const res=await request('/api/trial',{method:'POST',headers:{...headers,'Content-Type':'application/json'},
      body:JSON.stringify({id,action,entry}),keepalive:true,signal:AbortSignal.timeout(3500)})
    if(!res.ok)throw Error(String(res.status))
  }
  async function flush(){
    if(closed||sending)return
    clearTimeout(debounce)
    sending=true
    const entry=pending
    pending=undefined
    try{
      await post(!started?'start':entry?'change':'renew',entry)
      started=true
    }catch(e){
      if(!closed)onError(e.message==='409'?'Testplatz belegt oder Sitzung beendet.':'Testverbindung unterbrochen.')
    }finally{
      sending=false
      if(closed)post('stop').catch(()=>{})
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
      if(closed)return
      closed=true
      clearInterval(heartbeat)
      clearTimeout(debounce)
      if(!sending)post('stop').catch(()=>{})
    }
  }
}
