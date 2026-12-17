<script setup>
import {canPersist,setPersistent} from './layout.js'
const props=defineProps(['m'])
function remember(key,checked){
  const c=props.m.config
  // Expanded copies may share a cached template. Only edit this instance.
  c.definition={...c.definition}
  setPersistent(c.definition,key,checked)
}
</script>
<template>
  <label>Titel<input v-model="m.config.title" required maxlength="18"></label>
  <template v-if="m.config.definition&&!m.config.definition.release">
    <template v-for="(_,key) in m.config.definition.state" :key="key">
      <label v-if="canPersist(m.config.definition,key)">{{key}} nach Neustart behalten
        <input type="checkbox" :checked="m.config.definition.persist?.includes(key)" @change="remember(key,$event.target.checked)">
      </label>
    </template>
  </template>
  <label v-for="f in m.config.definition?.settings" :key="f.key">{{f.label}}
    <select v-if="f.type==='select'" v-model="m.config.values[f.key]">
      <option v-for="v in f.options" :key="v">{{v}}</option>
    </select>
    <input v-else-if="f.type==='number'" type="number" v-model.number="m.config.values[f.key]" :min="f.min" :max="f.max" required>
    <input v-else-if="f.type==='checkbox'" type="checkbox" v-model="m.config.values[f.key]">
    <input v-else-if="f.type==='date'" type="date" min="2000-01-01" max="2099-12-31" required v-model="m.config.values[f.key]">
    <input v-else :type="f.type" maxlength="40" v-model="m.config.values[f.key]">
  </label>
  <label v-if="m.config.engine==='world-v1'">UTC-Versatz (min)<input type="number" v-model.number="m.config.offset" required min="-720" max="840"></label>
  <label v-if="m.config.engine==='countdown-v1'">Zieldatum<input type="date" v-model="m.config.date" required min="2000-01-01" max="2099-12-31"></label>
  <label v-if="m.config.engine==='reminder-v1'">Intervall (min)<input type="number" v-model.number="m.config.minutes" required min="1" max="1440"></label>
  <div v-for="(phase,j) in m.config.phases" :key="j" class="phase">
    <input :aria-label="'Phase '+(j+1)" v-model="phase.label" maxlength="10" required>
    <input type="number" :aria-label="'Sekunden Phase '+(j+1)" v-model.number="phase.seconds" min="1" max="3599" required> s
    <button type="button" aria-label="Phase entfernen" :disabled="m.config.phases.length===1" @click="m.config.phases.splice(j,1)">×</button>
  </div>
  <button type="button" class="addphase" v-if="m.config.phases?.length<8" @click="m.config.phases.push({label:'Pause',seconds:60})">+ Phase</button>
</template>
