<script setup>
import {prepare,raster} from './raster.js'
import {decodeFrame} from './display.js'
import {elementBox} from './editor.js'
import {computed,watch,ref,watchPostEffect} from 'vue'
import {syncDay,calendarDay} from './layout.js'
const props=defineProps(['config','timezone','now','state','colors','selection'])
const palette=computed(()=>props.colors||{background:'#0b0e13',foreground:'#ffffff',accent:'#63edc1',danger:'#ff8499'})
const data=computed(()=>{
  const date=new Date(props.now)
  const timeZone=props.timezone==='UTC0'?'UTC':'Europe/Berlin'
  const [h,m,s]=date.toLocaleTimeString('de-DE',{timeZone,hour12:false}).split(':')
  const binary=n=>Number(n).toString(2).padStart(6,'0')
  const year=Number(date.toLocaleDateString('de-DE',{timeZone,year:'numeric'}))
  const day=Date.parse(date.toLocaleDateString('sv-SE',{timeZone}))
  const words=['zwoelf','eins','zwei','drei','vier','fuenf','sechs','sieben','acht','neun','zehn','elf']
  return {'time.binaryHour':binary(h),'time.binaryMinute':binary(m),'time.binarySecond':binary(s),
    'time.wordHour':words[(Number(h)+(m>=25?1:0))%12],
    'time.wordMinute':['Punkt','fuenf nach','zehn nach','Viertel nach','zwanzig nach','fuenf vor halb','halb','fuenf nach halb','zwanzig vor','Viertel vor','zehn vor','fuenf vor'][Math.floor(m/5)],
    'date.yearProgress':Math.floor(100*(day-Date.UTC(year,0,1))/(Date.UTC(year+1,0,1)-Date.UTC(year,0,1))),
    'time.hour':h,'time.minute':m,'time.second':s,'time.clock':h+':'+m,
    'date.weekday':date.toLocaleDateString('de-DE',{timeZone,weekday:'long'}),
    'date.formatted':date.toLocaleDateString('de-DE',{timeZone,day:'2-digit',month:'2-digit',year:'numeric'}),
    'date.dayProgress':Math.floor((Number(h)*60+Number(m))*100/1440),
    'system.freeHeap':138240,'system.uptime':Math.floor(performance.now()/1000),
    'wifi.rssi':-54,'wifi.connected':true,'weather.temperature':7.2,'weather.minimum':3.1,
    'weather.maximum':10.4,'weather.code':3}
})
watch(()=>[props.state,calendarDay(props.now,props.timezone)],([state,day])=>{
  if(state)syncDay(props.config,state,day)
},{immediate:true})
watch(()=>props.state?.expires,(expires,_,cleanup)=>{
  const state=props.state
  const timers=Object.entries(expires||{}).map(([k,end])=>setTimeout(()=>{
    if(state.expires[k]!==end)return
    state.vars[k]=props.config.definition.state[k]
    delete state.expires[k]
  },Math.max(0,end-Date.now())))
  cleanup(()=>timers.forEach(clearTimeout))
},{deep:true,immediate:true})
const elements=computed(()=>prepare(props.config,props.state,data.value,palette.value))
const canvas=ref()
let image
watchPostEffect(()=>{
  if(!canvas.value)return
  const ctx=canvas.value.getContext('2d',{alpha:false})
  image??=ctx.createImageData(128,160)
  decodeFrame(raster(elements.value,palette.value.background).buffer,image.data)
  ctx.putImageData(image,0,0)
})
const selected=computed(()=>elements.value[props.selection])
const box=computed(()=>selected.value?.show?elementBox(selected.value):null)
const handles=computed(()=>{
  const e=selected.value
  if(e.type==='line'){
    const dx=Math.sign(e.x2-e.x)*e.stroke/2,dy=Math.sign(e.y2-e.y)*e.stroke/2
    return [['start',e.x+.5-dx,e.y+.5-dy],['end',e.x2+.5+dx,e.y2+.5+dy]]
  }
  const {x,y,width,height}=box.value
  return [['nw',x,y],['ne',x+width,y],['sw',x,y+height],['se',x+width,y+height]]
})
</script>
<template>
<canvas ref="canvas" width="128" height="160" style="display:block;width:100%;height:100%;image-rendering:pixelated" aria-hidden="true"></canvas>
<svg v-if="selection!==undefined" viewBox="0 0 128 160" width="100%" height="100%" aria-hidden="true">
  <g v-for="(e,i) in elements" :key="i" :data-layer="i" v-show="e.show" stroke="transparent" fill="none">
    <line v-if="e.type==='line'" :x1="e.x+.5" :y1="e.y+.5" :x2="e.x2+.5" :y2="e.y2+.5" :stroke-width="Math.max(5,e.stroke)" stroke-linecap="round"/>
    <circle v-else-if="e.type==='circle'||e.type==='ring'" :cx="e.x+.5" :cy="e.y+.5" :r="e.radius"
      :stroke-width="Math.max(2,e.stroke)" :fill="e.fill||e.stroke>=2*e.radius?'transparent':'none'"/>
    <rect v-else-if="e.type==='rect'&&!e.fill" :x="e.x+.5" :y="e.y+.5" :width="Math.max(0.1,e.width-1)" :height="Math.max(0.1,e.height-1)" :stroke-width="e.stroke"/>
    <rect v-else-if="e.show" v-bind="elementBox(e)" fill="transparent" stroke="none"/>
    <rect v-if="e.show&&selection!==i" class="hoverBox" v-bind="elementBox(e)" pointer-events="none" fill="none" vector-effect="non-scaling-stroke"/>
  </g>
  <g v-if="box" class="selectionBox" fill="none" pointer-events="none">
    <rect v-bind="box" vector-effect="non-scaling-stroke" stroke-width="2"/>
    <g v-for="[key,x,y] in handles" :key="key" :transform="'translate('+x+' '+y+')'"
      :data-handle="key" :data-width="box.width" pointer-events="all"
      :style="{cursor:key.length>2?'move':key==='nw'||key==='se'?'nwse-resize':'nesw-resize'}">
      <rect x="-4" y="-4" width="8" height="8" stroke="none"/>
      <rect x="-1.7" y="-1.7" width="3.4" height="3.4" rx=".6" fill="#10151b" stroke-width=".7"/>
    </g>
  </g>
</svg>
</template>
