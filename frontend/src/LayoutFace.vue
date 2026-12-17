<script setup>
import BitmapText from './BitmapText.vue'
import {elementBox} from './editor.js'
import {computed,watch} from 'vue'
import {resolve,syncDay,calendarDay} from './layout.js'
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
const elements=computed(()=>props.config.definition.layout.map(e=>{
  const get=v=>resolve(v,props.config,props.state,data.value)
  const value=get(e.value),max=Number(get(e.max)),color=get(e.color)
  const ratio=max>0?Math.min(1,Math.max(0,Number(value)/max||0)):0
  const stroke=e.stroke||(e.type==='ring'?5:1)
  const frame=['rect','progress'].includes(e.type)?elementBox(e):null
  return {...e,ratio,stroke,frame,show:!['false','0','--'].includes(String(get(e.visible))),
    ink:/^#[0-9a-f]{6}$/i.test(color)?color:Object.hasOwn(palette.value,color)?palette.value[color]:palette.value.foreground,
    content:e.type==='number'&&value!=='--'?(Number(value)||0).toFixed(Math.max(0,Math.min(3,e.decimals||0))):value}
}))
const selected=computed(()=>elements.value[props.selection])
const box=computed(()=>selected.value?.show?elementBox(selected.value):null)
const handles=computed(()=>{
  const e=selected.value
  if(e.type==='line'){
    const dx=Math.sign(e.x2-e.x)*e.stroke/2,dy=Math.sign(e.y2-e.y)*e.stroke/2
    return [['start',e.x-dx,e.y-dy],['end',e.x2+dx,e.y2+dy]]
  }
  const {x,y,width,height}=box.value
  return [['nw',x,y],['ne',x+width,y],['sw',x,y+height],['se',x+width,y+height]]
})
</script>
<template>
<svg viewBox="0 0 128 160" width="100%" height="100%" :style="{background:palette.background}" aria-hidden="true">
  <g v-for="(e,i) in elements" :key="i" :data-layer="selection!==undefined?i:undefined" :class="{picked:selection===i}" v-show="e.show" :stroke="e.ink" :fill="e.fill?e.ink:'none'">
    <BitmapText v-if="e.type==='text'||e.type==='number'" :value="e.content" :x="e.x" :y="e.y" :ink="e.ink"
      :align="e.align||'left'" :size="e.size||1" :editable="selection!==undefined"/>
    <line v-else-if="e.type==='line'" :x1="e.x" :y1="e.y" :x2="e.x2" :y2="e.y2" :stroke-width="e.stroke||1" stroke-linecap="round"/>
    <template v-else-if="e.type==='rect'||e.type==='progress'">
      <rect v-if="(e.type==='rect'&&e.fill)||Math.min(e.frame.width,e.frame.height)<=2*e.stroke"
        v-bind="e.frame" :fill="e.ink" stroke="none"/>
      <template v-else>
        <rect :x="e.frame.x+e.stroke/2" :y="e.frame.y+e.stroke/2" :width="e.frame.width-e.stroke" :height="e.frame.height-e.stroke" :stroke-width="e.stroke" fill="none"/>
        <rect v-if="e.type==='progress'" :fill="e.ink" stroke="none" :x="e.frame.x+e.stroke"
          :y="e.frame.y+e.stroke+(e.vertical?Math.ceil((e.frame.height-2*e.stroke)*(1-e.ratio)):0)"
          :width="Math.floor((e.frame.width-2*e.stroke)*(e.vertical?1:e.ratio))"
          :height="Math.floor((e.frame.height-2*e.stroke)*(e.vertical?e.ratio:1))"/>
      </template>
    </template>
    <template v-else>
      <!-- SVG strokes wider than the diameter can leave a spurious inner contour. -->
      <circle v-if="e.type==='circle'&&!e.fill&&e.stroke>=2*e.radius"
        :cx="e.x" :cy="e.y" :r="e.radius+e.stroke/2" :fill="e.ink" stroke="none"/>
      <circle v-else-if="e.type==='circle'||e.stroke>1" :cx="e.x" :cy="e.y" :r="e.radius" :stroke-width="e.type==='circle'&&!e.fill?e.stroke:1"/>
      <circle v-if="e.type==='ring'&&e.ratio>0" :cx="e.x" :cy="e.y" :r="e.radius" :stroke-width="e.stroke" stroke-linecap="round" pathLength="100"
        :stroke-dasharray="(e.ratio*100)+' 100'" :transform="'rotate(-90 '+e.x+' '+e.y+')'"/>
    </template>
    <line v-if="selection!==undefined&&e.type==='line'" stroke="transparent" stroke-width="5" :x1="e.x" :y1="e.y" :x2="e.x2" :y2="e.y2"/>
    <rect v-if="selection!==undefined&&selection!==i" class="hoverBox" v-bind="elementBox(e)" pointer-events="none" fill="none" vector-effect="non-scaling-stroke"/>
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
