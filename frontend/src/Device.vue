<script setup>
import {computed,ref,watch,onMounted,onUnmounted} from 'vue'
import {time} from './interval.js'
const props=defineProps(['item','model','step','alternate','shell'])
const emit=defineEmits(['turn','click'])
const frames=import.meta.glob('./frames/*.svg',{eager:true,query:'?raw',import:'default'})
const frame=ref(1),now=ref(new Date())
const image=computed(()=>frames['./frames/'+(props.shell||frame.value)+'_IcoDesk_Animation.svg'])
const options=computed(()=>props.item.config)
const elapsed=ref(0)
let started=0
watch(()=>props.item,()=>{elapsed.value=0;started=0})
watch(()=>props.alternate,running=>{
  if(props.item.name!=='Community')return
  if(running)started=Date.now()
  else if(started){elapsed.value+=Date.now()-started;started=0}
})
const phase=computed(()=>{
  const phases=options.value.phases
  const ms=elapsed.value+(props.alternate?Math.max(0,now.value.getTime()-started):0)
  let t=Math.floor(ms/1000)%phases.reduce((n,p)=>n+p.seconds,0)
  for(const p of phases){
    if(t<p.seconds)return {label:p.label,left:time(p.seconds-t)}
    t-=p.seconds
  }
})
const screen=computed(()=>props.model.colors)
const local=computed(()=>({timeZone:props.model.timezone==='UTC0'?'UTC':'Europe/Berlin'}))
const day=computed(()=>now.value.toLocaleDateString('de-DE',{...local.value,weekday:'long'}))
const date=computed(()=>now.value.toLocaleDateString('de-DE',{...local.value,dateStyle:'medium'}))
const clock=computed(()=>now.value.toLocaleTimeString('de-DE',{...local.value,timeStyle:'short'}))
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
    <template v-if="item.name==='Community'"><small>{{options.title}}</small><em>{{phase.label}}</em><b>{{phase.left}}</b><strong>{{alternate?'Pause':'Start'}}</strong></template>
    <template v-else-if="item.name==='Weather'">
      <strong>{{options.location.name}}</strong>
      <svg viewBox="0 0 80 56" class="sky" fill="none" aria-hidden="true">
        <g stroke="#ffca55" stroke-width="3.2" stroke-linecap="round"><path v-for="i in 8" :key="i" :transform="'rotate('+45*i+' 31 27)'" d="M31 4v5"/></g>
        <circle cx="31" cy="27" r="13" fill="#ffca55"/>
        <path d="M32 51a11 11 0 0 1-1-22 16 16 0 0 1 30-1 11.6 11.6 0 1 1 1 23Z" fill="#daeafa" stroke="#fff" stroke-width="1.7"/>
        <path d="M22 44q6 4 15 2h24q9 0 12-6-1 11-12 11H32q-7 0-10-7" fill="#93b9dd"/>
      </svg>
      <template v-if="!!options.forecast!==alternate"><b class="range">11° / 19°</b><em>Morgen</em></template>
      <template v-else><b>18°C</b><em>Leicht bewölkt</em></template>
    </template>
    <template v-else-if="item.name==='DateTime'"><em>{{day}}</em><b>{{!!options.showDate!==alternate?date.split(' ').slice(0,2).join(' '):clock}}</b><strong>{{!!options.showDate!==alternate?now.getFullYear():date}}</strong></template>
    <template v-else-if="item.name==='Logo'"><Icon class="mark" name="brand" :style="{color:options.logoColor,animationDuration:options.animationSpeed*10+'ms',animationPlayState:!!options.animate!==alternate?'running':'paused'}"/></template>
    <template v-else><Icon name="WiFi" size="32"/><em>WLAN</em><strong>{{model.hostname}}.local</strong><small>192.168.1.42</small></template>
  </span>
  </slot>
</button>
</template>
