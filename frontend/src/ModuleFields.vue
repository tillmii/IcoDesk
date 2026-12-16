<script setup>
defineProps(['m'])
</script>
<template>
  <label>Titel<input v-model="m.config.title" required maxlength="18"></label>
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
