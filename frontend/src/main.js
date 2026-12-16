import {expandLayouts} from './layout.js'
import {createApp} from 'vue'
import {dynamic,limit,validInstance} from './marketplace.js'
import App from './App.vue'
import Icon from './Icon.vue'
import './style.css'

async function boot(){
  const root=document.querySelector('#app')
  const live=import.meta.env.MODE==='firmware'
  let device=null
  if(live){
    root.textContent='Verbindung mit IcoDesk …'
    try{
      const get=async path=>{
        const res=await fetch(path,{cache:'no-store',signal:AbortSignal.timeout(12000)})
        if(!res.ok)throw Error()
        return res.json()
      }
      const config=await expandLayouts(await get('/api/config'))
      const catalog=await get('/api/modules')
      if(!config.modules.some(m=>m.enabled)||config.modules.filter(dynamic).length>limit||config.modules.some(m=>dynamic(m)?!validInstance(m):!catalog.some(d=>d.id===m.name)))throw Error()
      device={config,catalog}
    }catch{
      root.textContent='IcoDesk nicht erreichbar. '
      const retry=document.createElement('button')
      retry.textContent='Erneut versuchen'
      retry.onclick=boot
      root.append(retry)
      return
    }
  }
  createApp(App,{device}).component('Icon',Icon).mount(root)
}
boot()
