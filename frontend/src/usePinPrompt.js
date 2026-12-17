import {onUnmounted,ref} from 'vue'

// Each dialog can only dismiss its own request. No PIN is passed to this endpoint.
export function usePinPrompt(){
  const hint=ref('')
  let active, timer
  const post=(id,body)=>fetch('/api/pin-display',{
    method:'POST',headers:{'X-IcoDesk-Dialog':id},body,
    keepalive:true,signal:AbortSignal.timeout(5000)
  })
  const manual='Keine PIN zu sehen? Fordere sie nach 15 Sekunden erneut an.'
  function close(){
    clearTimeout(timer)
    if(!active)return
    const id=active
    active=null
    post(id,'close').catch(()=>{})
  }
  async function open(){
    clearTimeout(timer)
    const id=active||Array.from(crypto.getRandomValues(new Uint8Array(16)),
      byte=>byte.toString(16).padStart(2,'0')).join('')
    active=id
    hint.value='Gib den Code vom Display ein.'
    try {
      const res=await post(id,'open')
      if(active!==id){
        // A fast cancellation may have reached the device before the open.
        if(res.ok)await post(id,'close')
        return
      }
      if(!res.ok){hint.value=manual;return}
      timer=setTimeout(()=>{hint.value=manual},60000)
    }catch{if(active===id)hint.value=manual}
  }
  window.addEventListener('pagehide',close)
  onUnmounted(()=>{
    window.removeEventListener('pagehide',close)
    close()
  })
  return {open,close,hint}
}
