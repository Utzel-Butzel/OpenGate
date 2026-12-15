#pragma once
// Keep samples in the viewing browser. Large histories never occupy board RAM.
namespace Scope {
inline const char *page = R"HTML(<h3 id=title></h3><select id=channel></select>
<button id=export>Save CSV</button><button id=clear>Clear</button>
<canvas id=plot width=560 height=180></canvas><p id=range></p>
<script>
let samples=[],seq,keys=[];
$('clear').onclick=()=>{samples=[];$('plot').getContext('2d').clearRect(0,0,560,180);$('range').textContent=''};
$('export').onclick=()=>{
 let a=document.createElement('a'),rows=['time_utc,'+keys.join(','),...samples.map(r=>r.join(','))];
 a.href=URL.createObjectURL(new Blob([rows.join('\n')],{type:'text/csv'}));a.download='opengate.csv';a.click();setTimeout(()=>URL.revokeObjectURL(a.href),1000)
};
function draw(){
 let n=$('channel').selectedIndex+1,v=samples.slice(-300).map(r=>r[n]),c=$('plot').getContext('2d');
 if(!v.length)return;
 let low=Math.min(...v),high=Math.max(...v);c.clearRect(0,0,560,180);c.beginPath();c.strokeStyle='#087364';c.lineWidth=2;
 v.forEach((y,i)=>c.lineTo(5+i*550/Math.max(1,v.length-1),170-155*(y-low)/(high-low||1)));
 c.stroke();$('range').textContent=low+' – '+high+' · '+samples.length+' samples'
}
$('channel').onchange=draw;
window.render=({sequence,last})=>{
 if(!sequence){seq=0;return}
 if(sequence===seq||last.value===null)return;
 seq=sequence;
 let fields=Object.keys(last),unit=last.unit||'';
 if(String(fields)!==String(keys)||unit!==$('title').textContent){
   $('clear').click();keys=fields;$('title').textContent=unit;
   $('channel').replaceChildren(...keys.map(k=>{let o=new Option(k,k);o.disabled=typeof last[k]!=='number';return o}));
   $('channel').selectedIndex=0;
 }
 samples.push([new Date().toISOString(),...keys.map(k=>last[k])]);if(samples.length>36000)samples.shift();draw()
}
</script>)HTML";
}
