import {readFileSync,writeFileSync} from 'node:fs'
import {parseCommunity,unpack} from '../frontend/src/community.js'

export function submit(raw,issue){
  const block=issue.body?.match(/^```json\r?\n([\s\S]*?)\r?\n```\s*$/m)
  if(!block||issue.pull_request)throw Error('Missing issue package')
  const bundle=JSON.parse(block[1])
  const {manifest}=unpack(bundle)
  if(manifest.id.split('/')[0]!==issue.user.login.toLowerCase())throw Error('Author mismatch')
  const catalog=JSON.parse(raw)
  const index=catalog.modules.findIndex(b=>b.manifest.id===manifest.id)
  if(index<0)catalog.modules.push(bundle)
  else {
    const rank=v=>v.split('.').reduce((n,k)=>10000*n+Number(k),0)
    if(rank(manifest.version)<=rank(catalog.modules[index].manifest.version))throw Error('Increase version')
    catalog.modules[index]=bundle
  }
  const output=JSON.stringify(catalog,null,2)+'\n'
  parseCommunity(output)
  return output
}
if(process.argv[2]==='--issue'){
  const file='marketplace/community.json'
  const {issue}=JSON.parse(readFileSync(process.env.GITHUB_EVENT_PATH,'utf8'))
  writeFileSync(file,submit(readFileSync(file,'utf8'),issue))
}
