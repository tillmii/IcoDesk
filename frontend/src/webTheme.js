import {defaultCase} from './appearance.js'

const rgb=hex=>hex.slice(1).match(/../g).map(pair=>parseInt(pair,16))
function mix(base,tint,weight){
  const target=rgb(tint)
  return '#'+rgb(base).map((v,i)=>Math.round(v+(target[i]-v)*weight).toString(16).padStart(2,'0')).join('')
}

function luminance(hex){
  const [r,g,b]=rgb(hex).map(v=>v/255).map(v=>v<=.04045?v/12.92:((v+.055)/1.055)**2.4)
  return .2126*r+.7152*g+.0722*b
}
export function contrast(a,b){
  const x=luminance(a),y=luminance(b)
  return (Math.max(x,y)+.05)/(Math.min(x,y)+.05)
}

export function webTheme({body=defaultCase.body,ring=defaultCase.ring,colors,adaptWeb}){
  if(adaptWeb===false)return {}
  const accent=colors.accent
  const active=mix('#0c0e12',accent,.20)
  const selected=mix('#171a20',accent,.12)
  const button=mix('#63edc1',accent,.8)
  // Keep the accent readable even on tinted panels and dark switch tracks.
  let ink=button
  for(let i=1;i<=20 && [active,selected,'#343941'].some(bg=>contrast(ink,bg)<4.5);i++){
    ink=mix(button,'#ffffff',i/20)
  }
  return {
    '--page':mix('#0e1014',body,.04),'--header':mix('#121419',body,.04),
    '--panel':mix('#171a20',body,.06),'--card':mix('#20232a',body,.06),
    '--stage':mix('#15181e',body,.06),'--line':mix('#30353d',body,.1),
    '--glow':ring+'26','--active':active,'--selected':selected,
    '--mint':ink,'--highlight':mix(ink,'#ffffff',.22),
    '--on-accent':contrast(ink,'#08241b')>=7?'#08241b':'#080a0e',
    '--rim':mix('#30353d',ink,.45)
  }
}
