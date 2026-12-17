<script setup>
import BitmapText from './BitmapText.vue'
import {cityBytes} from './bitmap.js'
import {computed,ref,watch,onMounted,onUnmounted} from 'vue'
import ModuleFace from './ModuleFace.vue'
const props=defineProps(['item','model','step','alternate','shell','state'])
const emit=defineEmits(['turn','click'])
const frames=import.meta.glob('./frames/*.svg',{eager:true,query:'?raw',import:'default'})
const frame=ref(1),now=ref(new Date())
const image=computed(()=>frames['./frames/'+(props.shell||frame.value)+'_IcoDesk_Animation.svg'])
const options=computed(()=>props.item.config)
const screen=computed(()=>props.model.colors)
const local=computed(()=>({timeZone:props.model.timezone==='UTC0'?'UTC':'Europe/Berlin'}))
const day=computed(()=>now.value.toLocaleDateString('de-DE',{...local.value,weekday:'long'}))
const date=computed(()=>now.value.toLocaleDateString('de-DE',{...local.value,day:'2-digit',month:'2-digit',year:'numeric'}))
const clock=computed(()=>now.value.toLocaleTimeString('de-DE',{...local.value,timeStyle:'short'}))
const dateView=computed(()=>!!options.value.showDate!==props.alternate)
const forecast=computed(()=>!!options.value.forecast!==props.alternate)
const city=computed(()=>cityBytes(options.value.location.name))
const host=computed(()=>props.model.hostname+'.local')
let timer,raf,x
onMounted(()=>timer=setInterval(()=>now.value=new Date(),1000))
onUnmounted(()=>{clearInterval(timer);cancelAnimationFrame(raf)})
watch(()=>props.step,(v,old)=>{
  cancelAnimationFrame(raf)
  if(matchMedia('(prefers-reduced-motion:reduce)').matches)return
  const start=performance.now()
  function draw(t){
    const n=Math.floor(Math.max(0,t-start)/12)
    // The exported SVG sequence runs opposite to the module order.
    frame.value=n>=30?1:1+(30-Math.sign(v-old)*n)%30
    if(n<30)raf=requestAnimationFrame(draw)
  }
  raf=requestAnimationFrame(draw)
})
function finish(e){
  if(x==null)return
  const delta=e.clientX-x;x=null
  if(Math.abs(delta)>35)emit('turn',delta>0?1:-1)
  else if(Math.abs(delta)<8)emit('click')
}
</script>
<template>
<button class="device" aria-label="Ansicht auf dem Display wechseln" :style="{'--body':model.body,'--ring':model.ring,'--accent':screen.accent}" @pointerdown="x=$event.clientX;$event.currentTarget.setPointerCapture($event.pointerId)" @pointercancel="x=null" @pointerup="finish" @click="!$event.detail && emit('click')">
  <span class="shell" v-html="image"></span>
  <slot>
  <span class="lcd" :style="{background:screen.background,color:screen.foreground}">
    <ModuleFace :colors="screen" v-if="options.engine" :config="options" :timezone="model.timezone" :state="state"/>
    <svg v-else-if="item.name==='Weather'" viewBox="0 0 128 160" width="100%" height="100%" :fill="screen.foreground">
      <BitmapText :value="city" :y="5" :size="city.length<=10?2:1"/>
      <BitmapText :value="forecast?'Morgen':'Jetzt'" :y="25" :ink="screen.accent"/>
      <svg viewBox="0 0 80 56" x="30" y="38" width="68" height="48" fill="none" aria-hidden="true">
        <g stroke="#ffca55" stroke-width="3.2" stroke-linecap="round"><path v-for="i in 8" :key="i" :transform="'rotate('+45*i+' 31 27)'" d="M31 4v5"/></g>
        <circle cx="31" cy="27" r="13" fill="#ffca55"/>
        <path d="M32 51a11 11 0 0 1-1-22 16 16 0 0 1 30-1 11.6 11.6 0 1 1 1 23Z" fill="#daeafa" stroke="#fff" stroke-width="1.7"/>
        <path d="M22 44q6 4 15 2h24q9 0 12-6-1 11-12 11H32q-7 0-10-7" fill="#93b9dd"/>
      </svg>
      <BitmapText value="Wolkig" :y="91"/>
      <BitmapText :value="forecast?'11 / 19 C':'18.0 C'" :y="109" :size="forecast?2:3"/>
      <circle :cx="forecast?98:88" :cy="forecast?111:112" :r="forecast?2:3" fill="none" :stroke="screen.foreground"/>
      <BitmapText value="Open-Meteo" :y="146" :ink="screen.accent"/>
    </svg>
    <svg v-else-if="item.name==='DateTime'" viewBox="0 0 128 160" width="100%" height="100%" :fill="screen.foreground">
      <BitmapText :value="day" :y="16" :size="2" :ink="screen.accent"/>
      <BitmapText :value="dateView?date.slice(0,6):clock" :y="63" :size="dateView?3:4"/>
      <BitmapText :value="dateView?date.slice(-4):date" :y="122" :size="2" :ink="screen.accent"/>
    </svg>
    <template v-else-if="item.name==='Logo'"><Icon class="mark" name="brand" :style="{color:options.logoColor,animationDuration:options.animationSpeed*10+'ms',animationPlayState:!!options.animate!==alternate?'running':'paused'}"/></template>
    <svg v-else viewBox="0 0 128 160" width="100%" height="100%" :fill="screen.foreground">
      <BitmapText value="WLAN" :y="12" :size="2" :ink="screen.accent"/>
      <BitmapText :value="host.length<=21?host:'Verbunden'" :y="42"/>
      <BitmapText value="192.168.1.42" :y="62" :ink="screen.accent"/>
      <BitmapText value="Speicher-PIN" :y="89"/>
      <BitmapText value="------" :y="105" :size="2"/>
      <BitmapText value="Reset: 5 s halten" :y="140"/>
    </svg>
  </span>
  </slot>
</button>
</template>
