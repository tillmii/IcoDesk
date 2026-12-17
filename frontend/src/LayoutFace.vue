<script setup>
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
  return {...e,ratio,show:!['false','0','--'].includes(String(get(e.visible))),
    ink:/^#[0-9a-f]{6}$/i.test(color)?color:Object.hasOwn(palette.value,color)?palette.value[color]:palette.value.foreground,
    content:e.type==='number'&&value!=='--'?(Number(value)||0).toFixed(Math.max(0,Math.min(3,e.decimals||0))):value}
}))
</script>
<template>
<svg viewBox="0 0 128 160" width="100%" height="100%" :style="{background:palette.background}" aria-hidden="true">
  <g v-for="(e,i) in elements" :key="i" :data-layer="selection!==undefined?i:undefined" :class="{picked:selection===i}" v-show="e.show" :stroke="e.ink" :fill="e.fill?e.ink:'none'">
    <text v-if="e.type==='text'||e.type==='number'" :x="e.x" :y="e.y+7*(e.size||1)" :fill="e.ink" stroke="none"
      :text-anchor="e.align==='center'?'middle':e.align==='right'?'end':'start'" font-family="monospace" :font-size="10*(e.size||1)">{{e.content}}</text>
    <line v-else-if="e.type==='line'" :x1="e.x" :y1="e.y" :x2="e.x2" :y2="e.y2" :stroke-width="e.stroke||1" stroke-linecap="round"/>
    <template v-else-if="e.type==='rect'||e.type==='progress'">
      <rect :x="e.x" :y="e.y" :width="e.width" :height="e.height"/>
      <rect v-if="e.type==='progress'" :fill="e.ink" stroke="none" :x="e.x" :y="e.y+(e.vertical?e.height*(1-e.ratio):0)"
        :width="e.width*(e.vertical?1:e.ratio)" :height="e.height*(e.vertical?e.ratio:1)"/>
    </template>
    <template v-else>
      <circle :cx="e.x" :cy="e.y" :r="e.radius"/>
      <circle v-if="e.type==='ring'" :cx="e.x" :cy="e.y" :r="e.radius" stroke-width="5" pathLength="100"
        :stroke-dasharray="(e.ratio*100)+' 100'" :transform="'rotate(-90 '+e.x+' '+e.y+')'"/>
    </template>
    <line v-if="selection!==undefined&&e.type==='line'" stroke="transparent" stroke-width="5" :x1="e.x" :y1="e.y" :x2="e.x2" :y2="e.y2"/>
  </g>
</svg>
</template>
