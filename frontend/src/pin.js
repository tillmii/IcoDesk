export function editPin(current,index,input){
  const digits=current.slice()
  const clean=input.replace(/[^0-9]/g,'').slice(0,6)
  if(input&&!clean)return {digits,focus:index,code:''}
  if(!clean){
    digits[index]=''
    return {digits,focus:index,code:''}
  }
  const start=clean.length===6?0:index
  for(let i=0;i<clean.length&&start+i<6;i++)digits[start+i]=clean[i]
  const next=start+clean.length
  const gap=digits.indexOf('')
  return {digits,focus:next<6?next:gap<0?5:gap,code:gap<0?digits.join(''):''}
}
