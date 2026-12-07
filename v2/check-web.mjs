// Example: /tmp/web-check | node v2/check-web.mjs visual-report/v2-policy.wasm
import { readFileSync } from "node:fs";
import { createInterface } from "node:readline";
const fail=()=>{throw Error("Unexpected strategy exception");};
const unavailable=()=>8;
const {instance}=await WebAssembly.instantiate(readFileSync(process.argv[2]),{
  env:{__cxa_allocate_exception:fail,__cxa_throw:fail},
  wasi_snapshot_preview1:{fd_close:unavailable,fd_seek:unavailable,fd_write:unavailable,fd_prestat_get:unavailable,
    fd_prestat_dir_name:unavailable,clock_time_get:()=>52,proc_exit:fail}
});
const e=instance.exports;e._initialize();
function write(ptr,ints){new Int32Array(e.memory.buffer,ptr,ints.length).set(ints);}
function quietTurns(history,round){
  const seen=[new Set(),new Set()];
  let quiet=0;
  for(const [type,rd,seat,slot] of history){
    if(rd!==round)continue;
    if(type===1)seen[seat].add(slot);
    if(type===3){
      quiet=seen[seat].has(slot)?quiet+1:0;
      seen[seat].add(slot);
    }
  }
  return quiet;
}
let rows=0;const phases=[0,0,0];
for await(const line of createInterface({input:process.stdin})){
  const r=JSON.parse(line);rows++;phases[r.phase]++;
  write(e.events_ptr(r.history.length),r.history.flat());
  write(e.boards_ptr(),[...r.own,...r.opp]);write(e.counts_ptr(),r.unseen);write(e.discards_ptr(),r.pile);
  for(let p=0;p<r.expected.length;p++){
    const actual=e.move(p,r.phase,...r.scores,r.round,r.turn,r.closer,r.stock_size,r.drawn,r.pile.length,-1);
    if(actual!==r.expected[p])throw Error("Wasm decision differs on row "+rows+", player "+p+": "+actual+" vs "+r.expected[p]);
  }
  // The manual form supplies equivalent board, counts and quiet stretch.
  const quiet=quietTurns(r.history,r.round);
  e.events_ptr(0);
  for(let p=0;p<3;p++){
    const actual=e.move(p,r.phase,...r.scores,0,quiet+1,r.closer,r.stock_size,r.drawn,r.pile.length,quiet);
    if(actual!==r.expected[p])throw Error("Manual adviser differs on row "+rows+", player "+p+": "+actual+" vs "+r.expected[p]);
  }
}
if(!rows||phases.includes(0))throw Error("Incomplete phase coverage: "+phases);
console.log(rows+" public states, "+3*rows+" native-to-WebAssembly decisions agree. Opening/pile/stock states: "+phases.join("/"));
