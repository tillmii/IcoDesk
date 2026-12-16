export const defaultCase = {body:'#dadde3',ring:'#53ebbf'}
const valid = value => typeof value==='string' && /^#[0-9a-f]{6}$/i.test(value)

export function hasCase(config){
  return valid(config?.body) && valid(config?.ring)
}

export function deviceModel(config,legacy){
  const {body,ring}=hasCase(config)?config:hasCase(legacy)?legacy:defaultCase
  return {...config,body,ring}
}

// Keep independent local edits, including edits to just one of the two colors.
export function syncCase(model,saved,remote){
  if(!hasCase(remote))return
  for(const key of ['body','ring']){
    if(model[key]===saved[key])model[key]=remote[key]
    saved[key]=remote[key]
  }
}
