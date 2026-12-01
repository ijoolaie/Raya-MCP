import fs from "node:fs/promises";
import path from "node:path";
import { spawn } from "node:child_process";
import { StringDecoder } from "node:string_decoder";
import { randomUUID } from "node:crypto";
import { z } from "zod";
import { structuredToolError, classifyToolError } from "./tool-errors.mjs";
import { brokerModeEnabled, decodeBrokerUtf8, getFileInfoViaBroker, listDirectoryViaBroker, readFileTailViaBroker, readMultipleFilesViaBroker, readFileChunkViaBroker, closeReadSnapshotForSession, createDirectoryViaBroker, moveFileViaBroker } from "./broker-client.mjs";
const MAX_TEXT=256*1024, MAX_TOTAL=1024*1024, MAX_OUTPUT=128*1024;
let MAX_SESSIONS=64, MAX_SEARCHES=8, SEARCH_MAX_RESULTS=500, SEARCH_MAX_DEPTH=8;
let settingsLoaded=false, pendingStarts=0, shuttingDown=false;
let settingsWriteChain=Promise.resolve();
const pendingStartsByOwner=new Map(), pendingSearchesByOwner=new Map(), closingOwners=new Set(), ownerCloseCleanupComplete=new Set();
const sessions=new Map(), searches=new Map(), recentCalls=[];
const stats={calls:0,errors:0,byTool:Object.create(null),errorsByCode:Object.create(null),durationsMs:[]};
const now=()=>new Date().toISOString();
const SEARCH_TTL_MS=15*60*1000, FINISHED_SESSION_TTL_MS=60*60*1000, SESSION_SWEEP_MS=5*60*1000;
function pruneSearches({evictOldest=false}={}){
 const cutoff=Date.now()-SEARCH_TTL_MS;let expired=0,evicted=0;
 for(const [id,s] of searches){const created=Date.parse(s.createdAt);if(!Number.isFinite(created)||created<cutoff){searches.delete(id);expired++;}}
 if(evictOldest){while(searches.size>=MAX_SEARCHES){let oldestId=null,oldestTime=Infinity;for(const [id,s] of searches){const created=Date.parse(s.createdAt)||0;if(created<oldestTime){oldestTime=created;oldestId=id;}}if(oldestId===null)break;searches.delete(oldestId);evicted++;}}
 return {expired,evicted};
}
function result(v){return {content:[{type:"text",text:typeof v==="string"?v:JSON.stringify(v,null,2)}]};}
function within(root,target){const rel=path.relative(root,target);return rel===""||(!rel.startsWith("..")&&!path.isAbsolute(rel));}
async function securePath(input,roots,{allowMissing=false}={}){
 if(typeof input!=="string"||!input.trim())throw new Error("A non-empty path is required.");
 const absolute=path.resolve(input),root=roots.find(r=>within(path.resolve(r),absolute));
 if(!root)throw new Error("Path is outside the configured workspace allowlist.");
 const realRoot=await fs.realpath(root);let probe=absolute;const suffix=[];
 while(true){try{await fs.lstat(probe);break;}catch(e){if(e.code!=="ENOENT"||!allowMissing)throw e;const parent=path.dirname(probe);if(parent===probe)throw e;suffix.unshift(path.basename(probe));probe=parent;}}
 const realProbe=await fs.realpath(probe);if(!within(realRoot,realProbe))throw new Error("Path resolves outside the configured workspace allowlist.");
 let target=realProbe;for(const part of suffix)target=path.join(target,part);
 if(!within(realRoot,target))throw new Error("Path resolves outside the configured workspace allowlist.");
 return {absolute,realRoot,target};
}
async function noSymlinkAncestors(target,root){let p=target;while(within(root,p)){const st=await fs.lstat(p);if(st.isSymbolicLink())throw new Error("Symbolic links are not accepted by this operation.");if(p===root)break;p=path.dirname(p);}}
function bounded(s,max=MAX_OUTPUT){s=String(s??"");return s.length>max?s.slice(-max)+"\n...[output truncated]":s;}
export function resolveToolOwnerId(extra) {
 const sessionId = typeof extra?.sessionId === "string" && extra.sessionId.length > 0
  ? extra.sessionId
  : (() => {
    const headers = extra?.requestInfo?.headers;
    const value = typeof headers?.get === "function" ? headers.get("mcp-session-id")
      : headers?.["mcp-session-id"] ?? headers?.["Mcp-Session-Id"];
    return Array.isArray(value) ? value[0] : value;
   })();
 if (typeof sessionId === "string" && sessionId.length > 0) return "mcp:" + sessionId;
 return !process.argv.includes("--http") ? "stdio:" + process.pid : null;
}
export function recordToolCall(name,start,ok,ownerId,errorCode=null) {
 const durationMs=Date.now()-start;
 stats.calls++;
 stats.byTool[name]=(stats.byTool[name]||0)+1;
 if(!ok){stats.errors++;if(errorCode)stats.errorsByCode[errorCode]=(stats.errorsByCode[errorCode]||0)+1;}
 stats.durationsMs.push(durationMs);
 if(stats.durationsMs.length>500)stats.durationsMs.shift();
 recentCalls.push({tool:name,at:now(),durationMs,ok,ownerId,errorCode:errorCode||undefined});
 if(recentCalls.length>100)recentCalls.shift();
}
function pushCall(name,start,ok,ownerId,errorCode=null){recordToolCall(name,start,ok,ownerId,errorCode);}

const requestContextByServer = new WeakMap();
function addTool(server,name,description,schema,handler){
 server.tool(name,description,schema,async(args,extra)=>{
  const context=requestContextByServer.get(server);
  const requestEntry=context?.httpRequestControllerFor?.(extra);
  const handlerExtra=context?.withHttpDisconnectSignal?context.withHttpDisconnectSignal(extra):extra;
  const start=Date.now();
  try{const out=await handler(args,handlerExtra);pushCall(name,start,true,resolveToolOwnerId(handlerExtra));return out;}
  catch(e){const structured=structuredToolError(e);pushCall(name,start,false,resolveToolOwnerId(handlerExtra),structured.structuredContent.error.code);return structured;}
  finally{context?.releaseHttpRequestController?.(extra,requestEntry);}
 });
}
function throwIfAborted(signal){
 if(signal?.aborted){const error=new Error("MCP request was cancelled.");error.name="AbortError";throw error;}
}
function waitForDelay(ms,signal){
 if(!signal)return new Promise(resolve=>setTimeout(resolve,ms));
 if(signal.aborted){const error=new Error("MCP request was cancelled.");error.name="AbortError";return Promise.reject(error);}
 return new Promise((resolve,reject)=>{
  const finish=error=>{clearTimeout(timer);signal.removeEventListener("abort",onAbort);error?reject(error):resolve();};
  const onAbort=()=>{const error=new Error("MCP request was cancelled.");error.name="AbortError";finish(error);};
  const timer=setTimeout(()=>finish(),ms);
  signal.addEventListener("abort",onAbort,{once:true});
 });
}
function view(s){return {sessionId:s.id,pid:s.pid,command:s.command,argumentCount:s.args.length,cwd:s.cwd,status:s.status,startedAt:s.startedAt,endedAt:s.endedAt||null,lastOutputAt:s.lastOutputAt,exitCode:s.exitCode,timedOut:s.timedOut,outputBytes:Buffer.byteLength(s.stdout,"utf8")+Buffer.byteLength(s.stderr,"utf8"),outputChars:s.stdout.length+s.stderr.length,stdoutBaseOffset:s.stdoutBase||0,stderrBaseOffset:s.stderrBase||0,stdoutTotalChars:s.stdoutTotal||s.stdout.length,stderrTotalChars:s.stderrTotal||s.stderr.length,stdinSupported:Boolean(s.child.stdin.writable)};}
function append(current,chunk){return bounded(current+chunk,MAX_OUTPUT);}
function appendSessionText(s, stream, text){
 if(!text)return;
 const baseKey=stream+"Base", totalKey=stream+"Total";
 const next=String(s[stream]||"")+text;
 const overflow=Math.max(0,next.length-MAX_OUTPUT);
 s[stream]=overflow?next.slice(overflow):next;
 s[baseKey]=(s[baseKey]||0)+overflow;
 s[totalKey]=(s[totalKey]||0)+text.length;
 s.lastOutputAt=now();
}
function appendSessionOutput(s, stream, chunk){
 appendSessionText(s,stream,s[stream+"Decoder"].write(chunk));
}
function safeChildEnv(overrides={}){
 const allowed=["PATH","SystemRoot","WINDIR","TEMP","TMP","USERPROFILE","APPDATA","LOCALAPPDATA","ProgramFiles","ProgramFiles(x86)","ComSpec","PROCESSOR_ARCHITECTURE","PATHEXT"];
 const out={}; for(const key of allowed) if(process.env[key]!==undefined) out[key]=process.env[key];
 for(const [key,value] of Object.entries(overrides)){
  if(!/^[A-Za-z_][A-Za-z0-9_]*$/.test(key)) throw new Error("Invalid environment variable name.");
  if(/TOKEN|SECRET|PASSWORD|API_KEY|CREDENTIAL|AUTH/i.test(key)) throw new Error("Setting secret-like environment variables is blocked.");
  out[key]=value;
 }
 return out;
}
function waitForChildClose(child, timeoutMs){
 if(child.closed||child.exitCode!==null||child.signalCode!==null)return Promise.resolve(true);
 return new Promise(resolve=>{
  let settled=false;
  const finish=value=>{if(settled)return;settled=true;clearTimeout(timer);child.off("close",onClose);resolve(value);};
  const onClose=()=>finish(true);
  const timer=setTimeout(()=>finish(false),timeoutMs);
  child.once("close",onClose);
 });
}
function runTaskkillBounded(pid,force,timeoutMs){
 return new Promise((resolve,reject)=>{
  const args=["/pid",String(pid),"/t"];if(force)args.push("/f");
  const killer=spawn("taskkill.exe",args,{windowsHide:true,shell:false,stdio:"ignore",env:safeChildEnv()});
  let settled=false;
  const finish=value=>{if(settled)return;settled=true;clearTimeout(timer);killer.off("error",onError);killer.off("close",onClose);resolve(value);};
  const onError=error=>{if(settled)return;settled=true;clearTimeout(timer);killer.off("close",onClose);reject(error);};
  const onClose=code=>finish({exitCode:code,timedOut:false});
  const timer=setTimeout(()=>{try{killer.kill();}catch{}finish({exitCode:null,timedOut:true});},timeoutMs);
  killer.once("error",onError);killer.once("close",onClose);
 });
}
async function terminateTree(s, force=true, waitMs=5000){
 if(!s?.pid||!s?.child)throw new Error("Managed process has no PID or child handle.");
 if(s.terminationPromise)return await s.terminationPromise;
 if(s.status!=="running"||s.child.closed||s.child.exitCode!==null||s.child.signalCode!==null)
  return {pid:s.pid,status:s.status,exitCode:s.exitCode??s.child.exitCode,exitConfirmed:true,terminationRequested:false};
 const operation=(async()=>{
  const exited=waitForChildClose(s.child,waitMs);
  let helper=null,terminationError=null;
  try{
   if(process.platform==="win32")helper=await runTaskkillBounded(s.pid,force,Math.min(3000,waitMs));
   else s.child.kill(force?"SIGKILL":"SIGTERM");
  }catch(error){terminationError=String(error?.message||error).slice(0,240);}
  const exitConfirmed=await exited;
  if(!exitConfirmed)throw new Error("Termination was requested but process close was not confirmed before the deadline."+ (terminationError?" "+terminationError:""));
  if(s.status==="running")s.status="terminated";
  if(s.timer)clearTimeout(s.timer);
  return {pid:s.pid,status:s.status,exitCode:s.exitCode??s.child.exitCode,exitConfirmed:true,terminationRequested:true,helperExitCode:helper?.exitCode??null,helperTimedOut:helper?.timedOut??false,terminationError};
 })();
 s.terminationPromise=operation;
 try{return await operation;}
 finally{if(s.terminationPromise===operation)s.terminationPromise=null;}
}
export async function closeManagedSessionsForOwner(ownerId,{waitMs=5000}={}) {
 if(typeof ownerId!=="string"||!ownerId) return {requested:0,terminated:0,removed:0};
 closingOwners.add(ownerId);
 const drainDeadline=Date.now()+waitMs;
 while(((pendingStartsByOwner.get(ownerId)||0)+(pendingSearchesByOwner.get(ownerId)||0))>0&&Date.now()<drainDeadline) await new Promise(resolve=>setTimeout(resolve,10));
 const undrainedStarts=pendingStartsByOwner.get(ownerId)||0;
 const undrainedSearches=pendingSearchesByOwner.get(ownerId)||0;
 const owned=[...sessions.entries()].filter(([,session])=>session.ownerId===ownerId);
 const running=owned.filter(([,session])=>session.status==="running");
 for(const [,session] of running) session.terminationRequested=true;
 const outcomes=await Promise.allSettled(running.map(([,session])=>terminateTree(session,true,waitMs)));
 const failures=outcomes.map((outcome,index)=>outcome.status==="rejected"||!outcome.value?.exitConfirmed
  ? {sessionId:running[index][0],error:String(outcome.reason?.message||"Process exit was not confirmed.").slice(0,240)}
  : null).filter(Boolean);
 if(undrainedStarts>0||undrainedSearches>0) failures.unshift({pendingStarts:undrainedStarts,pendingSearches:undrainedSearches,error:"MCP session operations did not drain before close; new launches and searches remain blocked."});
 if(failures.length) throw new Error("MCP session process cleanup incomplete: "+JSON.stringify(failures));
 for(const [id] of owned) sessions.delete(id);
 ownerCloseCleanupComplete.add(ownerId);releaseOwnerClosingIfIdle(ownerId);
 return {requested:running.length,terminated:outcomes.length,removed:owned.length,pendingStarts:0,pendingSearches:0};
}
export function closeSearchesForOwner(ownerId) {
 if(typeof ownerId!=="string"||!ownerId) return {removed:0};
 let removed=0;
 for(const [id,search] of searches) if(search.ownerId===ownerId){searches.delete(id);removed++;}
 releaseOwnerClosingIfIdle(ownerId);
 return {removed};
}

export async function shutdownManagedProcesses({waitMs=5000}={}){
 shuttingDown=true;
 const drainDeadline=Date.now()+waitMs;
 while(pendingStarts>0&&Date.now()<drainDeadline)await new Promise(resolve=>setTimeout(resolve,10));
 const undrainedStarts=pendingStarts;
 const running=[...sessions.values()].filter(session=>session.status==="running");
 for(const session of running)session.terminationRequested=true;
 const outcomes=await Promise.allSettled(running.map(session=>terminateTree(session,true,waitMs)));
 const failures=outcomes.map((outcome,index)=>outcome.status==="rejected"?{sessionId:running[index].id,error:String(outcome.reason?.message||outcome.reason).slice(0,240)}:null).filter(Boolean);
 if(undrainedStarts>0)failures.unshift({pendingStarts:undrainedStarts,error:"Start operations did not drain before the shutdown deadline; new launches remain blocked by the shutdown gate."});
 if(failures.length)throw new Error("Managed process shutdown incomplete: "+JSON.stringify(failures));
 return {requested:running.length,terminated:outcomes.filter(outcome=>outcome.status==="fulfilled").length,remaining:[...sessions.values()].filter(session=>session.status==="running").length,pendingStarts};
}
function runPowerShellBounded(command, timeoutMs=10000){
 return new Promise((resolve,reject)=>{
  const child=spawn("powershell.exe",["-NoLogo","-NoProfile","-NonInteractive","-Command",command],{windowsHide:true,shell:false,env:safeChildEnv(),stdio:["ignore","pipe","pipe"]});
  const session={pid:child.pid||null,child,status:"running",exitCode:null};
  let stdout="",stderr="",timedOut=false,settled=false;
  const appendBounded=(current,chunk,max=16*1024)=>{const next=current+chunk;return next.length>max?next.slice(-max):next;};
  const finish=(error,value)=>{if(settled)return;settled=true;clearTimeout(timer);if(error)reject(error);else resolve(value);};
  child.stdout.on("data",b=>{stdout=appendBounded(stdout,b.toString());});
  child.stderr.on("data",b=>{stderr=appendBounded(stderr,b.toString());});
  child.once("error",error=>finish(error));
  child.once("close",code=>{session.status="exited";session.exitCode=code;finish(null,{stdout,stderr,exitCode:code,timedOut,exitConfirmed:true});});
  const timer=setTimeout(async()=>{
   if(settled)return;
   timedOut=true;
   try{
    const termination=await terminateTree(session,true,5000);
    if(!termination.exitConfirmed)throw new Error("PowerShell helper exit was not confirmed after timeout.");
    finish(null,{stdout,stderr,exitCode:session.exitCode,timedOut:true,exitConfirmed:true,terminationRequested:true});
   }catch(error){finish(error);}
  },timeoutMs);
 });
}

function pruneFinishedSessions(){
 const cutoff=Date.now()-FINISHED_SESSION_TTL_MS;
 for(const [id,s] of sessions){
  if(s.status!=="running" && Date.parse(s.endedAt||s.lastOutputAt||s.startedAt)<cutoff) sessions.delete(id);
 }
}
setInterval(pruneFinishedSessions,SESSION_SWEEP_MS).unref();
function requireSession(id,ownerId){const s=sessions.get(id);if(!s||!ownerId||s.ownerId!==ownerId)throw new Error("Unknown or expired process session ID.");return s;}
function releaseOwnerClosingIfIdle(ownerId){if(ownerCloseCleanupComplete.has(ownerId)&&(pendingStartsByOwner.get(ownerId)||0)===0&&(pendingSearchesByOwner.get(ownerId)||0)===0){closingOwners.delete(ownerId);ownerCloseCleanupComplete.delete(ownerId);}}
function releasePendingStart(ownerId){pendingStarts=Math.max(0,pendingStarts-1);const remaining=(pendingStartsByOwner.get(ownerId)||1)-1;if(remaining>0)pendingStartsByOwner.set(ownerId,remaining);else pendingStartsByOwner.delete(ownerId);}
function beginOwnerOperation(map,ownerId){map.set(ownerId,(map.get(ownerId)||0)+1);let released=false;return ()=>{if(released)return;released=true;const remaining=(map.get(ownerId)||1)-1;if(remaining>0)map.set(ownerId,remaining);else map.delete(ownerId);releaseOwnerClosingIfIdle(ownerId);};}
async function walk(root,{maxFiles=10000,maxDepth=12,includeHidden=false,onEntry}={}){let count=0;const stack=[{dir:root,depth:0}];while(stack.length&&count<maxFiles){const {dir,depth}=stack.pop();let entries;try{entries=await fs.readdir(dir,{withFileTypes:true});}catch(error){if(depth===0)throw error;continue;}for(const e of entries){if(count>=maxFiles)break;if(!includeHidden&&e.name.startsWith("."))continue;const full=path.join(dir,e.name);count++;await onEntry({path:full,name:e.name,isDirectory:e.isDirectory(),isFile:e.isFile(),depth});if(e.isDirectory()&&!e.isSymbolicLink()&&depth<maxDepth)stack.push({dir:full,depth:depth+1});}}return count;}
async function walkBroker(root,{roots,maxFiles=10000,maxDepth=12,includeHidden=false,onEntry,shouldStop,signal}={}){
 let count=0,truncated=false,errorsTruncated=false;const errors=[];const stack=[{dir:root,depth:0}];
 while(stack.length&&count<maxFiles){
   throwIfAborted(signal);
  if(shouldStop?.()){truncated=true;break;}
  const {dir,depth}=stack.pop();let page;
  try{page=await listDirectoryViaBroker({input:dir,maxEntries:Math.min(2000,Math.max(1,maxFiles-count)),allowedRoots:roots,signal});}
  catch(error){if(signal?.aborted||error?.name==="AbortError")throw error;if(depth===0)throw error;if(errors.length<100)errors.push({path:dir,error:"Directory could not be enumerated."});else errorsTruncated=true;continue;}
  if(page.truncated)truncated=true;
  for(const entry of page.entries){
   throwIfAborted(signal);
   if(shouldStop?.()){truncated=true;break;}
   if(!includeHidden&&entry.hidden)continue;
   if(count>=maxFiles){truncated=true;break;}
   const full=path.join(dir,entry.name);count++;
   await onEntry({path:full,name:entry.name,isDirectory:entry.isDirectory,isFile:entry.type==="file",isReparsePoint:entry.reparsePoint,depth});
   if(entry.isDirectory&&!entry.reparsePoint&&depth<maxDepth)stack.push({dir:full,depth:depth+1});
  }
  if(page.truncated||count>=maxFiles)truncated=true;
 }
 if(stack.length)truncated=true;
 return {count,truncated,errors,errorsTruncated};
}
function safeRegex(pattern,flags="i"){if(pattern.length>500)throw new Error("Search pattern is too long (max 500 characters).");try{return new RegExp(pattern,flags.replace(/[^gimsuy]/g,""));}catch{throw new Error("Invalid regular expression.");}}
export function registerAdvancedTools(server,options={}) {
 const {ROOTS}=options;
 requestContextByServer.set(server,options);
 async function loadSettings(){
  if(settingsLoaded)return;
  const bridgeRoot=ROOTS.find(r=>path.basename(r).toLowerCase()==="local-mcp-bridge")||ROOTS[ROOTS.length-1];
  try{const c=JSON.parse(await fs.readFile(path.join(bridgeRoot,"raya-config.json"),"utf8"));if(Number.isInteger(c.maxSessions)&&c.maxSessions>=1&&c.maxSessions<=64)MAX_SESSIONS=c.maxSessions;if(Number.isInteger(c.maxSearches)&&c.maxSearches>=1&&c.maxSearches<=8)MAX_SEARCHES=c.maxSearches;if(Number.isInteger(c.searchMaxResults)&&c.searchMaxResults>=1&&c.searchMaxResults<=2000)SEARCH_MAX_RESULTS=c.searchMaxResults;if(Number.isInteger(c.searchMaxDepth)&&c.searchMaxDepth>=0&&c.searchMaxDepth<=12)SEARCH_MAX_DEPTH=c.searchMaxDepth;}catch(e){if(e.code!=="ENOENT")throw new Error("Raya config file is invalid; repair raya-config.json before changing settings.");}settingsLoaded=true;
 }
  async function startBrokerSearch({inputs,pattern,mode,regex,maxResults,maxDepth,includeHidden,extensions,ownerId,signal=null}){
    throwIfAborted(signal);
   if(mode!=="content"&&mode!=="filename")throw new Error("Unsupported Broker search mode.");
   await loadSettings();pruneSearches();maxResults=Math.min(maxResults,SEARCH_MAX_RESULTS);maxDepth=Math.min(maxDepth,SEARCH_MAX_DEPTH);
   const matcher=regex?safeRegex(pattern):null,started=Date.now(),found=[],directoryErrors=[];let scanned=0,truncated=false,errorsTruncated=false,skippedLargeFiles=0,skippedFiles=0;
   const exts=new Set(extensions.map(e=>e.toLowerCase().startsWith(".")?e.toLowerCase():"."+e.toLowerCase()));
   const snapshotSession=randomUUID();
   for(const root of inputs){
     throwIfAborted(signal);
    const scan=await walkBroker(root,{roots:ROOTS,maxFiles:10000,maxDepth,includeHidden,signal,shouldStop:()=>Date.now()-started>8000||found.length>=maxResults,onEntry:async e=>{
       throwIfAborted(signal);
      scanned++;
      if(e.isDirectory||e.isReparsePoint)return;
      if(exts.size&&!exts.has(path.extname(e.name).toLowerCase()))return;
      if(mode==="filename"){
       const matched=matcher?(matcher.lastIndex=0,matcher.test(e.name)):e.name.toLowerCase().includes(pattern.toLowerCase());
       if(matched)found.push({path:e.path,match:e.name});
       return;
      }
      let first,bytes;
     try{
      first=await readFileChunkViaBroker({input:e.path,offsetBytes:0,maxBytes:256*1024-16,allowedRoots:ROOTS,sessionId:snapshotSession,signal});
      if(first.totalBytes>MAX_TEXT){if(first.snapshotId)await closeReadSnapshotForSession(snapshotSession,first.snapshotId);skippedLargeFiles++;return;}
      bytes=Buffer.from(first.contentBase64,"base64");
      if(!first.done){
       const snapshot=first.snapshotId;
       try{
        const next=await readFileChunkViaBroker({input:e.path,offsetBytes:first.nextOffsetBytes,maxBytes:MAX_TEXT-first.nextOffsetBytes,allowedRoots:ROOTS,sessionId:snapshotSession,snapshotId:snapshot,signal});
        const nextBytes=Buffer.from(next.contentBase64,"base64");
        const joined=Buffer.concat([bytes,nextBytes]);bytes.fill(0);nextBytes.fill(0);bytes=joined;
        if(!next.done){skippedLargeFiles++;return;}
       }finally{if(snapshot)await closeReadSnapshotForSession(snapshotSession,snapshot);}
      }
      const text=decodeBrokerUtf8(bytes);bytes.fill(0);bytes=null;
      const lines=text.split(/\r?\n/);
      for(let i=0;i<lines.length;i++){
       const matched=matcher?(matcher.lastIndex=0,matcher.test(lines[i])):lines[i].toLowerCase().includes(pattern.toLowerCase());
       if(matched){found.push({path:e.path,line:i+1,match:lines[i].slice(0,500)});if(found.length>=maxResults)break;}
      }
     }catch(error){if(signal?.aborted||error?.name==="AbortError")throw error;skippedFiles++;}
     finally{if(bytes)bytes.fill(0);}
    }});
    if(scan.truncated)truncated=true;for(const directoryError of scan.errors){if(directoryErrors.length<100)directoryErrors.push(directoryError);else errorsTruncated=true;}if(scan.errorsTruncated)errorsTruncated=true;
    if(Date.now()-started>8000||found.length>=maxResults)break;
   }
    throwIfAborted(signal);
   if(closingOwners.has(ownerId))throw new Error("MCP session is closing; new searches are disabled.");pruneSearches({evictOldest:true});const id=randomUUID(),s={id,ownerId,pattern,mode,roots:inputs,results:found,createdAt:now(),scanned,truncated,next:0};searches.set(id,s);
   const page=found.slice(0,50);s.next=page.length;
   return {searchId:id,pattern,mode,scanned,totalFound:found.length,truncated,skippedFiles,skippedLargeFiles,errors:directoryErrors,errorsTruncated,results:page,nextPageAvailable:found.length>page.length,note:truncated?"Scan hit a safety/time/result/directory-page limit; narrow roots or filters.":directoryErrors.length?"Scan completed with inaccessible directories.":"Scan completed."};
  }
 addTool(server,"get_config","Return supported Raya MCP settings without secrets.",{},async()=>{await loadSettings();return result({configVersion:1,platform:process.platform,nodeVersion:process.version,allowedRoots:ROOTS,settings:{maxSessions:MAX_SESSIONS,maxSearches:MAX_SEARCHES,searchMaxResults:SEARCH_MAX_RESULTS,searchMaxDepth:SEARCH_MAX_DEPTH},limits:{textReadBytes:MAX_TEXT,writeBytes:MAX_TEXT,aggregateReadBytes:MAX_TOTAL,chunkReadBytes:MAX_TEXT,chunkWriteBytes:200*1024,maxUploadBytes:32*1024*1024,outputChars:MAX_OUTPUT},capabilities:{processSessions:true,progressiveSearch:true,formatAdapters:true,brokerMode:brokerModeEnabled(),arbitraryPowerShell:process.env.MCP_ENABLE_POWERSHELL==="true"},security:{shellIsSandboxed:false,secretsIncluded:false,sessionScopedProcessAndSearch:true}});});
 addTool(server,"set_config_value","Persist one allowlisted numeric runtime setting; secret, root, shell, and auth settings cannot be changed through this tool.",{key:z.enum(["sessions.maxSessions","search.maxSessions","search.maxResults","search.maxDepth"]),value:z.number().int()},async({key,value})=>{await loadSettings();const limits={"sessions.maxSessions":[1,64],"search.maxSessions":[1,8],"search.maxResults":[1,2000],"search.maxDepth":[0,12]};const [min,max]=limits[key];if(value<min||value>max)throw new Error("Value outside allowed range "+min+".."+max+".");if(key==="sessions.maxSessions")MAX_SESSIONS=value;if(key==="search.maxSessions")MAX_SEARCHES=value;if(key==="search.maxResults")SEARCH_MAX_RESULTS=value;if(key==="search.maxDepth")SEARCH_MAX_DEPTH=value;const bridgeRoot=ROOTS.find(r=>path.basename(r).toLowerCase()==="local-mcp-bridge")||ROOTS[ROOTS.length-1];const config={maxSessions:MAX_SESSIONS,maxSearches:MAX_SEARCHES,searchMaxResults:SEARCH_MAX_RESULTS,searchMaxDepth:SEARCH_MAX_DEPTH};const target=path.join(bridgeRoot,"raya-config.json"),temp=target+".tmp-"+randomUUID();const write=settingsWriteChain.then(async()=>{try{await fs.writeFile(temp,JSON.stringify(config,null,2),{flag:"wx"});await fs.rename(temp,target);}catch(e){await fs.rm(temp,{force:true}).catch(()=>{});throw e;}});settingsWriteChain=write.catch(()=>{});await write;return result({updated:key,value,persisted:true,config});});
 addTool(server,"get_usage_stats","Get bounded in-memory tool usage statistics without content or secrets.",{},async(_args,extra)=>{const ownerId=resolveToolOwnerId(extra);return result({calls:stats.calls,errors:stats.errors,byTool:stats.byTool,errorsByCode:stats.errorsByCode,durationSampleCount:stats.durationsMs.length,averageDurationMs:stats.durationsMs.length?Math.round(stats.durationsMs.reduce((a,b)=>a+b,0)/stats.durationsMs.length):0,activeSessions:[...sessions.values()].filter(s=>s.status==="running"&&s.ownerId===ownerId).length,activeSearches:[...searches.values()].filter(s=>s.ownerId===ownerId).length,collectedAt:now()});});
 addTool(server,"get_recent_tool_calls","Get recent tool-call metadata; command contents and secrets are not recorded.",{limit:z.number().int().min(1).max(100).optional().default(20)},async({limit},extra)=>{const ownerId=resolveToolOwnerId(extra);return result(recentCalls.filter(call=>call.ownerId===ownerId).slice(-limit).reverse().map(({tool,at,durationMs,ok,errorCode})=>({tool,at,durationMs,ok,...(errorCode?{errorCode}:{})})));});
 addTool(server,"create_directory","Create a directory under an allowed workspace root.",{path:z.string().min(1),recursive:z.boolean().optional().default(true)},async({path:input,recursive},extra)=>{if(brokerModeEnabled()){throwIfAborted(extra?.signal);return result(await createDirectoryViaBroker({input,recursive,allowedRoots:ROOTS,signal:extra?.signal}));}const {target,realRoot}=await securePath(input,ROOTS,{allowMissing:true});const parent=await securePath(path.dirname(target),ROOTS,{allowMissing:true});if(!within(realRoot,parent.target))throw new Error("Parent resolves outside workspace root.");await fs.mkdir(target,{recursive});return result({created:target,recursive});});
 addTool(server,"get_file_info","Return file or directory metadata without reading contents.",{path:z.string().min(1)},async({path:input},extra)=>{if(brokerModeEnabled())return result(await getFileInfoViaBroker({input,allowedRoots:ROOTS,signal:extra?.signal}));const {target}=await securePath(input,ROOTS);const s=await fs.lstat(target);return result({path:target,type:s.isSymbolicLink()?"symlink":s.isDirectory()?"directory":s.isFile()?"file":"other",sizeBytes:s.size,createdAt:s.birthtime.toISOString(),modifiedAt:s.mtime.toISOString(),accessedAt:s.atime.toISOString(),readonly:(s.mode&0o200)===0,symlink:s.isSymbolicLink()});});
 addTool(server,"read_multiple_files","Read multiple UTF-8 files with per-file errors and aggregate size limits.",{paths:z.array(z.string().min(1)).min(1).max(20)},async({paths},extra)=>{if(brokerModeEnabled())return result(await readMultipleFilesViaBroker({inputs:paths,allowedRoots:ROOTS,signal:extra?.signal}));const files=[];let total=0;for(const input of paths){try{const {target}=await securePath(input,ROOTS);const s=await fs.stat(target);if(!s.isFile())throw new Error("Path is not a file.");if(s.size>MAX_TEXT)throw new Error("File exceeds 256 KiB.");if(total+s.size>MAX_TOTAL)throw new Error("Aggregate read limit of 1 MiB exceeded.");const content=await fs.readFile(target,"utf8");total+=s.size;files.push({path:target,sizeBytes:s.size,content});}catch(e){files.push({path:input,error:String(e?.message||e).slice(0,240)});}}return result({files,totalBytes:total});});
 addTool(server,"list_directory","List entries with bounded recursive depth; symlink directories are not followed.",{path:z.string().min(1),recursive:z.boolean().optional().default(false),maxDepth:z.number().int().min(0).max(8).optional().default(2),maxEntries:z.number().int().min(1).max(2000).optional().default(500),includeHidden:z.boolean().optional().default(false)},async({path:input,recursive,maxDepth,maxEntries,includeHidden},extra)=>{if(brokerModeEnabled()){const entries=[];const scan=await walkBroker(input,{roots:ROOTS,maxFiles:maxEntries,maxDepth:recursive?maxDepth:0,includeHidden,signal:extra?.signal,onEntry:async e=>entries.push({path:e.path,name:e.name,type:e.isDirectory?"directory":e.isFile?"file":"other",depth:e.depth,isReparsePoint:e.isReparsePoint})});return result({root:input,entries,count:entries.length,truncated:scan.truncated,errors:scan.errors,errorsTruncated:scan.errorsTruncated});}const {target}=await securePath(input,ROOTS);const entries=[];await walk(target,{maxFiles:maxEntries,maxDepth:recursive?maxDepth:0,includeHidden,onEntry:async e=>entries.push({path:e.path,name:e.name,type:e.isDirectory?"directory":e.isFile?"file":"other",depth:e.depth})});return result({root:target,entries,count:entries.length,truncated:entries.length>=maxEntries});});
 addTool(server,"move_file","Move/rename within one allowed root; destination overwrite is prohibited.",{source:z.string().min(1),destination:z.string().min(1)},async({source,destination},extra)=>{if(brokerModeEnabled()){throwIfAborted(extra?.signal);return result(await moveFileViaBroker({source,destination,allowedRoots:ROOTS,signal:extra?.signal}));}const src=await securePath(source,ROOTS),dst=await securePath(destination,ROOTS,{allowMissing:true});await noSymlinkAncestors(src.target,src.realRoot);if(src.realRoot!==dst.realRoot)throw new Error("Move must remain within the same configured workspace root.");try{await fs.lstat(dst.target);throw new Error("Destination already exists; overwrite is not supported.");}catch(e){if(e.code!=="ENOENT")throw e;}await fs.rename(src.target,dst.target);return result({moved:src.target,to:dst.target});});
 addTool(server,"edit_block","Replace an exact text block; ambiguous matches fail unless expectedCount is specified.",{path:z.string().min(1),search:z.string().min(1).max(50000),replace:z.string().max(50000),expectedCount:z.number().int().min(1).max(1000).optional().default(1),previewOnly:z.boolean().optional().default(false)},async({path:input,search,replace,expectedCount,previewOnly})=>{if(brokerModeEnabled())throw new Error("edit_block is disabled in Broker mode: no safe identity-conditional atomic replacement primitive is established; no filesystem fallback was attempted.");const {target,realRoot}=await securePath(input,ROOTS);await noSymlinkAncestors(target,realRoot);const s=await fs.stat(target);if(!s.isFile()||s.size>MAX_TEXT)throw new Error("Edit requires a regular text file no larger than 256 KiB.");const original=await fs.readFile(target,"utf8");let count=0,offset=0;while((offset=original.indexOf(search,offset))!==-1){count++;offset+=search.length;}if(count!==expectedCount)throw new Error("Exact match count mismatch: expected "+expectedCount+", found "+count+".");const updated=original.split(search).join(replace);if(Buffer.byteLength(updated)>MAX_TEXT)throw new Error("Edited file would exceed 256 KiB.");if(previewOnly)return result({previewOnly:true,path:target,replacements:count,beforeBytes:s.size,afterBytes:Buffer.byteLength(updated),changed:updated!==original});const temp=target+".raya-tmp-"+randomUUID();try{await fs.writeFile(temp,updated,{encoding:"utf8",flag:"wx"});await fs.rename(temp,target);}catch(e){await fs.rm(temp,{force:true}).catch(()=>{});throw e;}return result({edited:target,replacements:count,beforeBytes:s.size,afterBytes:Buffer.byteLength(updated)});});
 addTool(server,"start_process","Start a managed process using an executable and argument array; no shell interpolation.",{executable:z.string().min(1).max(260),args:z.array(z.string().max(4096)).max(100).optional().default([]),cwd:z.string().min(1),timeoutMs:z.number().int().min(1000).max(86400000).optional(),env:z.record(z.string().max(4096)).optional(),initialWaitMs:z.number().int().min(0).max(5000).optional().default(250)},async({executable,args,cwd,timeoutMs,env,initialWaitMs},extra)=>{const ownerId=resolveToolOwnerId(extra);if(!ownerId)throw new Error("A stable MCP session is required for managed process sessions.");if(closingOwners.has(ownerId))throw new Error("MCP session is closing; new process launches are disabled.");
  await loadSettings();
  throwIfAborted(extra?.signal);
  if(shuttingDown)throw new Error("Process manager is shutting down; new process launches are disabled.");
  for(const [oldId,oldSession] of sessions){
   if(sessions.size<MAX_SESSIONS)break;
   if(oldSession.status!=="running")sessions.delete(oldId);
  }
  const activeCount=[...sessions.values()].filter(session=>session.status==="running").length;
  if(activeCount+pendingStarts>=MAX_SESSIONS)throw new Error("Maximum concurrent managed process sessions reached.");
  pendingStarts++;
  pendingStartsByOwner.set(ownerId,(pendingStartsByOwner.get(ownerId)||0)+1);
  let reservationHeld=true;
  try{
   const {target:workdir}=await securePath(cwd,ROOTS);
   throwIfAborted(extra?.signal);
   if(shuttingDown)throw new Error("Process manager is shutting down; new process launches are disabled.");
   if(closingOwners.has(ownerId))throw new Error("MCP session is closing; new process launches are disabled.");
   const envOut=safeChildEnv(env||{});
   const child=spawn(executable,args,{cwd:workdir,env:envOut,windowsHide:true,shell:false,stdio:["pipe","pipe","pipe"]});
   const id=randomUUID();
   const s={id,ownerId,pid:child.pid||null,command:executable,args,cwd:workdir,child,status:"running",startedAt:now(),endedAt:null,lastOutputAt:now(),exitCode:null,timedOut:false,stdout:"",stderr:"",stdoutBase:0,stderrBase:0,stdoutTotal:0,stderrTotal:0,stdoutDecoder:new StringDecoder("utf8"),stderrDecoder:new StringDecoder("utf8")};
   sessions.set(id,s);
   releasePendingStart(ownerId);reservationHeld=false;
   child.stdout.on("data",chunk=>appendSessionOutput(s,"stdout",chunk));
   child.stderr.on("data",chunk=>appendSessionOutput(s,"stderr",chunk));
   child.on("error",error=>{s.status="failed";appendSessionText(s,"stderr",String(error.message));s.endedAt=now();});
   child.on("close",code=>{
    appendSessionText(s,"stdout",s.stdoutDecoder.end());
    appendSessionText(s,"stderr",s.stderrDecoder.end());
    s.status=s.timedOut?"timed_out":code===0?"exited":s.terminationRequested?"terminated":"failed";
    s.exitCode=code;s.endedAt=now();if(s.timer)clearTimeout(s.timer);
   });
   if(timeoutMs)s.timer=setTimeout(()=>{
    if(s.status==="running"){s.timedOut=true;terminateTree(s,true).catch(error=>{s.terminationError=String(error?.message||error).slice(0,240);});}
   },timeoutMs);
   try{
    if(initialWaitMs)await waitForDelay(initialWaitMs,extra?.signal);
    throwIfAborted(extra?.signal);
   }catch(error){
    s.terminationRequested=true;
    await terminateTree(s,true).catch(terminationError=>{s.terminationError=String(terminationError?.message||terminationError).slice(0,240);});
    throw error;
   }
   return result({...view(s),stdout:s.stdout,stderr:s.stderr});
  }finally{if(reservationHeld)releasePendingStart(ownerId);}
 });
 addTool(server,"read_process_output","Read incremental output from a managed process session.",{sessionId:z.string().uuid(),stdoutOffset:z.number().int().min(0).optional().default(0),stderrOffset:z.number().int().min(0).optional().default(0),maxChars:z.number().int().min(1).max(MAX_OUTPUT).optional().default(16000)},async({sessionId,stdoutOffset,stderrOffset,maxChars},extra)=>{const s=requireSession(sessionId,resolveToolOwnerId(extra));const stdoutTotal=s.stdoutTotal||s.stdout.length,stderrTotal=s.stderrTotal||s.stderr.length;const so=Math.min(stdoutTotal,Math.max(stdoutOffset,s.stdoutBase||0)),eo=Math.min(stderrTotal,Math.max(stderrOffset,s.stderrBase||0));return result({...view(s),stdout:s.stdout.slice(so-(s.stdoutBase||0),so-(s.stdoutBase||0)+maxChars),stderr:s.stderr.slice(eo-(s.stderrBase||0),eo-(s.stderrBase||0)+maxChars),stdoutNextOffset:so+Math.min(maxChars,Math.max(0,stdoutTotal-so)),stderrNextOffset:eo+Math.min(maxChars,Math.max(0,stderrTotal-eo)),stdoutLength:stdoutTotal,stderrLength:stderrTotal,stdoutDroppedBefore:s.stdoutBase||0,stderrDroppedBefore:s.stderrBase||0});});
 addTool(server,"interact_with_process","Send stdin to a running managed process.",{sessionId:z.string().uuid(),input:z.string().max(16000),appendNewline:z.boolean().optional().default(false)},async({sessionId,input,appendNewline},extra)=>{const s=requireSession(sessionId,resolveToolOwnerId(extra));if(s.status!=="running"||s.child.stdin.destroyed||!s.child.stdin.writable)throw new Error("Process session is not accepting stdin.");s.child.stdin.write(input+(appendNewline?"\n":""));return result({sent:true,sessionId,characters:input.length,newlineAdded:appendNewline});});
 addTool(server,"list_sessions","List managed sessions without environment variables or secret values.",{includeFinished:z.boolean().optional().default(true)},async({includeFinished},extra)=>{const ownerId=resolveToolOwnerId(extra);return result([...sessions.values()].filter(s=>s.ownerId===ownerId&&(includeFinished||s.status==="running")).map(view));});
 addTool(server,"force_terminate","Terminate one managed session by opaque session ID.",{sessionId:z.string().uuid(),force:z.boolean().optional().default(false)},async({sessionId,force},extra)=>{const s=requireSession(sessionId,resolveToolOwnerId(extra));if(s.status!=="running")return result({sessionId,alreadyStopped:true,status:s.status,exitCode:s.exitCode});s.terminationRequested=true;const outcome=await terminateTree(s,force);return result({sessionId,terminationRequested:true,terminated:true,...outcome});});
 addTool(server,"list_processes","List visible Windows processes without command lines or environment values.",{},async()=>{
  if(process.platform!=="win32")throw new Error("list_processes currently supports Windows only.");
  // tasklist avoids the PowerShell startup and module-loading overhead that can
  // exceed CI runner timeouts. CSV output is locale-independent and bounded.
  const child=spawn("tasklist.exe",["/FO","CSV","/NH"],{windowsHide:true,shell:false,env:safeChildEnv(),stdio:["ignore","pipe","pipe"]});
  const output=await new Promise((resolve,reject)=>{
   let out="",err="",settled=false;
   const finish=(error,value)=>{if(settled)return;settled=true;clearTimeout(timer);error?reject(error):resolve(value);};
   const timer=setTimeout(()=>{try{child.kill();}catch{}finish(new Error("Process listing timed out."));},10000);
   child.stdout.on("data",b=>{out=append(out,b.toString());if(out.length>1024*1024){try{child.kill();}catch{}finish(new Error("Process listing output exceeded the 1 MiB safety limit."));}});
   child.stderr.on("data",b=>{err=append(err,b.toString());});
   child.once("error",e=>finish(e));
   child.once("close",code=>code===0?finish(null,out):finish(new Error(err||"Process listing failed.")));
  });
  const parseCsvRow=line=>{
   const fields=[];let value="",quoted=false;
   for(let i=0;i<line.length;i++){
    const ch=line[i];
    if(ch==='"'&&quoted&&line[i+1]==='"'){value+='"';i++;}
    else if(ch==='"')quoted=!quoted;
    else if(ch===","&&!quoted){fields.push(value);value="";}
    else value+=ch;
   }
   fields.push(value);return fields;
  };
  const processes=[];
  for(const line of output.split(/\r?\n/)){
   if(!line.trim())continue;
   const fields=parseCsvRow(line),pid=Number(fields[1]);
   if(!Number.isSafeInteger(pid)||pid<1)continue;
   const memory=Number(String(fields[4]||"").replace(/[^0-9]/g,""));
   processes.push({pid,name:String(fields[0]||"").replace(/\.exe$/i,""),cpuSeconds:null,workingSetBytes:Number.isFinite(memory)?memory*1024:null});
   if(processes.length>=1000)break;
  }
  return result({count:processes.length,processes});
 });
 addTool(server,"kill_process","Terminate a specific OS PID after checking its live process name; requires explicit confirmation.",{pid:z.number().int().min(1),expectedName:z.string().min(1).max(260),confirm:z.literal(true)},async({pid,expectedName})=>{
  if(process.platform!=="win32")throw new Error("kill_process currently supports Windows only.");
  if([...sessions.values()].some(s=>s.status==="running"&&s.pid===pid))throw new Error("Use force_terminate with the managed session ID for Raya-owned processes.");
  const safeName=expectedName.replace(/'/g,"''");
  const command="$p = [System.Diagnostics.Process]::GetProcessById("+pid+"); if ($p.ProcessName -ine '"+safeName+"') { exit 23 }; $p.Kill(); if (-not $p.WaitForExit(5000)) { exit 24 }; exit 0";
  const stopped=await runPowerShellBounded(command,7000);
  if(stopped.timedOut||stopped.exitCode!==0||!stopped.exitConfirmed)throw new Error("OS process identity-bound termination failed or timed out.");
  return result({terminationRequested:true,pid,processName:expectedName,helperExitConfirmed:stopped.exitConfirmed,processExitConfirmed:true});
 });
 addTool(server,"start_search","Search filenames or UTF-8 contents under allowed roots and return a bounded first page.",{roots:z.array(z.string().min(1)).min(1).max(10),pattern:z.string().min(1).max(500),mode:z.enum(["filename","content"]).optional().default("content"),regex:z.boolean().optional().default(false),maxResults:z.number().int().min(1).max(2000).optional().default(500),maxDepth:z.number().int().min(0).max(12).optional().default(8),includeHidden:z.boolean().optional().default(false),extensions:z.array(z.string().max(20)).max(50).optional().default([])},async({roots:inputs,pattern,mode,regex,maxResults,maxDepth,includeHidden,extensions},extra)=>{const ownerId=resolveToolOwnerId(extra);if(!ownerId)throw new Error("A stable MCP session is required for progressive search.");if(closingOwners.has(ownerId))throw new Error("MCP session is closing; new searches are disabled.");const releaseSearch=beginOwnerOperation(pendingSearchesByOwner,ownerId);try{if(brokerModeEnabled())return result(await startBrokerSearch({inputs,pattern,mode,regex,maxResults,maxDepth,includeHidden,extensions,ownerId,signal:extra?.signal}));await loadSettings();pruneSearches();maxResults=Math.min(maxResults,SEARCH_MAX_RESULTS);maxDepth=Math.min(maxDepth,SEARCH_MAX_DEPTH);const roots=[];for(const input of inputs)roots.push((await securePath(input,ROOTS)).target);const matcher=regex?safeRegex(pattern):null,started=Date.now(),found=[];let scanned=0,truncated=false;const exts=new Set(extensions.map(e=>e.toLowerCase().startsWith(".")?e.toLowerCase():"."+e.toLowerCase()));outer:for(const root of roots){await walk(root,{maxFiles:10000,maxDepth,includeHidden,onEntry:async e=>{scanned++;if(Date.now()-started>8000||found.length>=maxResults){truncated=true;return;}if(e.isDirectory)return;if(exts.size&&!exts.has(path.extname(e.name).toLowerCase()))return;if(mode==="filename"){const ok=matcher?(matcher.lastIndex=0,matcher.test(e.name)):e.name.toLowerCase().includes(pattern.toLowerCase());if(ok)found.push({path:e.path,match:e.name});}else{try{const st=await fs.stat(e.path);if(st.size>MAX_TEXT)return;const data=await fs.readFile(e.path,"utf8"),lines=data.split(/\r?\n/);for(let i=0;i<lines.length;i++){const ok=matcher?(matcher.lastIndex=0,matcher.test(lines[i])):lines[i].toLowerCase().includes(pattern.toLowerCase());if(ok){found.push({path:e.path,line:i+1,match:lines[i].slice(0,500)});if(found.length>=maxResults){truncated=true;break;}}}}catch{}}}});if(Date.now()-started>8000||found.length>=maxResults)break outer;}if(closingOwners.has(ownerId))throw new Error("MCP session is closing; new searches are disabled.");pruneSearches({evictOldest:true});const id=randomUUID(),s={id,ownerId,pattern,mode,roots,results:found,createdAt:now(),scanned,truncated,next:0};searches.set(id,s);const page=found.slice(0,50);s.next=page.length;return result({searchId:id,pattern,mode,scanned,totalFound:found.length,truncated,results:page,nextPageAvailable:found.length>page.length,note:truncated?"Scan hit a safety/time/result limit; narrow roots or filters.":"Scan completed."});}finally{releaseSearch();}});
 addTool(server,"get_more_search_results","Return the next page from a search session.",{searchId:z.string().uuid(),pageSize:z.number().int().min(1).max(100).optional().default(50)},async({searchId,pageSize},extra)=>{pruneSearches();const s=searches.get(searchId);if(!s||s.ownerId!==resolveToolOwnerId(extra))throw new Error("Unknown or expired search session.");const results=s.results.slice(s.next,s.next+pageSize);s.next+=results.length;return result({searchId,results,returned:results.length,nextOffset:s.next,totalFound:s.results.length,nextPageAvailable:s.next<s.results.length,truncated:s.truncated});});
 addTool(server,"list_searches","List search session metadata.",{},async(_args,extra)=>{pruneSearches();const ownerId=resolveToolOwnerId(extra);return result([...searches.values()].filter(s=>s.ownerId===ownerId).map(s=>({searchId:s.id,pattern:s.pattern,mode:s.mode,createdAt:s.createdAt,expiresAt:new Date(Date.parse(s.createdAt)+SEARCH_TTL_MS).toISOString(),scanned:s.scanned,totalFound:s.results.length,nextOffset:s.next,truncated:s.truncated})));});
 addTool(server,"stop_search","Remove a search session and release its memory.",{searchId:z.string().uuid()},async({searchId},extra)=>{const s=searches.get(searchId);if(!s||s.ownerId!==resolveToolOwnerId(extra))throw new Error("Unknown or expired search session.");searches.delete(searchId);return result({searchId,removed:true});});
 addTool(server,"get_prompts","Return built-in workflow prompts for common development tasks.",{},async()=>result([{name:"inspect-project",prompt:"Inspect project structure, scripts, tests, and status before changes."},{name:"implement-feature",prompt:"Read AGENTS.md and HANDOFF.md; implement one tested vertical slice and update docs."},{name:"security-review",prompt:"Review path boundaries, secrets, shell execution, process cleanup, limits, and transport authentication."},{name:"desktop-commander-parity",prompt:"Compare the parity matrix with current implementation; implement the next unverified family and test it."}]));
 addTool(server,"give_feedback_to_desktop_commander","Record a local parity feedback note; no external service is contacted.",{topic:z.string().min(1).max(200),feedback:z.string().min(1).max(4000)},async({topic,feedback})=>result({recordedLocally:true,externalTransmission:false,topic,feedbackCharacters:feedback.length}));
 addTool(server,"read_file_tail","Read the end of a bounded UTF-8 text/log file.",{path:z.string().min(1),lines:z.number().int().min(1).max(2000).optional().default(100)},async({path:input,lines},extra)=>{if(brokerModeEnabled())return result(await readFileTailViaBroker({input,lines,allowedRoots:ROOTS,signal:extra?.signal}));const {target}=await securePath(input,ROOTS),s=await fs.stat(target);if(!s.isFile())throw new Error("Path is not a file.");const start=Math.max(0,s.size-MAX_TEXT),fh=await fs.open(target,"r");try{const b=Buffer.alloc(s.size-start);await fh.read(b,0,b.length,start);const rows=b.toString("utf8").split(/\r?\n/);if(rows.at(-1)==="")rows.pop();return result({path:target,truncatedAtStart:start>0,totalBytes:s.size,tail:rows.slice(-lines).join("\n")});}finally{await fh.close();}});
}