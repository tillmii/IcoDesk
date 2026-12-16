const shape=(v,n)=>v && typeof v==='object' && !Array.isArray(v) && Object.keys(v).length===n
const label=(v,n)=>typeof v==='string' && v.length<=n && /^[!-~][ -~]*$/.test(v)
export function validInterval(v){
  return !!(shape(v,3)&&v.engine==='interval-v1'&&label(v.title,18)&&Array.isArray(v.phases)
    &&v.phases.length>=1&&v.phases.length<=8&&v.phases.every(p=>shape(p,2)&&label(p.label,10)
      &&Number.isInteger(p.seconds)&&p.seconds>=1&&p.seconds<=3599))
}
export function time(seconds){
  return [Math.floor(seconds/60),seconds%60].map(n=>String(n).padStart(2,'0')).join(':')
}
