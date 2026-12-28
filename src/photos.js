// Read standard TIFF fields in a JPEG APP1 segment. Ignore missing or malformed tags.
function photoFields(bytes){
    const result=[];
    try{
        const data=new DataView(Uint8Array.from(bytes).buffer);
        let off=2;
        while(off+10<data.byteLength){
            const len=data.getUint16(off+2);
            if(data.getUint16(off)===0xffe1&&data.getUint32(off+4)===0x45786966)break;
            if(len<2||data.getUint16(off)===0xffda)return result;
            off+=2+len;
        }
        const start=off+10,little=data.getUint16(start)===0x4949;
        const u16=i=>data.getUint16(start+i,little),u32=i=>data.getUint32(start+i,little);
        if(u16(2)!==42)return result;
        const fields=new Map();
        function readDirectory(at){
            const count=Math.min(512,u16(at));
            for(let n=0;n<count;n++){
                const i=at+2+n*12,tag=u16(i),type=u16(i+2),len=u32(i+4),value=u32(i+8);
                if(type===2&&len&&len<=200){
                    const buf=new Uint8Array(data.buffer,start+(len<=4?i+8:value),len);
                    fields.set(tag,new TextDecoder().decode(buf).replace(/\0/g,'').trim());
                }else if(type===3&&len===1)fields.set(tag,u16(i+8));
                else if(type===4&&len===1)fields.set(tag,value);
                else if((type===5||type===10)&&len===1&&u32(value+4)){
                    const num=type===5?u32(value):data.getInt32(start+value,little);
                    fields.set(tag,num/u32(value+4));
                }
            }
        }
        readDirectory(u32(4));
        if(fields.get(0x8769))readDirectory(fields.get(0x8769));
        const add=(tag,key,format=String)=>{
            const v=fields.get(tag);if(v!==undefined&&v!=='')result.push([key,format(v)]);
        };
        add(0x9003,'Date taken');add(271,'Camera make');add(272,'Camera model');
        add(0x829d,'Aperture',v=>'f/'+Number(v.toFixed(2)));
        add(0x829a,'Exposure',v=>v>0&&v<1?'1/'+Math.round(1/v)+' s':v+' s');
        add(0x8827,'ISO');add(0x920a,'Focal length',v=>Number(v.toFixed(2))+' mm');
        add(0x9204,'Exposure bias',v=>Number(v.toFixed(2))+' EV');
        add(0xa403,'White balance',v=>v?'Manual':'Auto');add(0x9209,'Flash',v=>v&1?'Fired':'Off');
    }catch{}
    return result;
}
const tip=$('#hoverInfo');
let hoverRow,hoverTimer;
function hideInfo(){
    clearTimeout(hoverTimer);tip.hidden=true;hoverRow=null;
}
function showInfo(el,x,y){
    const i=+el.closest('.pane').id[1],T=cur(i),r=T.rows[el.dataset.n];
    if(!r||!el.isConnected||!S.tips||DG||MQ||$('#cm').style.display==='block')return;
    const p=rp(T,r),picture=!r.dir&&IMG.test(ext(r.name));
    tip.innerHTML=`<strong>${esc(r.name)}</strong><small>${esc(typeName(r))}</small><div class=infoBody>${picture?'<img alt="">':''}<dl></dl></div>`;
    tip.hidden=false;
    const fields=[];
    if(!r.dir||r.dsz)fields.push(['Size',fmt(r.size)]);
    if(r.mtime)fields.push(['Modified',when(r.mtime)]);
    if(r.ctime)fields.push(['Created',when(r.ctime)]);
    if(attrText(r))fields.push(['Attributes',attrText(r)]);
    const place=()=>{
        if(hoverRow!==el||!el.isConnected)return;
        tip.querySelector('dl').innerHTML=fields.map(([k,v])=>`<dt>${esc(k)}</dt><dd>${esc(String(v))}</dd>`).join('');
        tip.style.left=Math.max(6,Math.min(x+14,innerWidth-tip.offsetWidth-8))+'px';
        tip.style.top=(y+tip.offsetHeight+26>innerHeight?Math.max(6,y-tip.offsetHeight-10):y+20)+'px';
    };
    place();
    if(!picture){
        if(r.dir||isMedia(r)){
            tip.querySelector('.infoBody').insertAdjacentHTML('beforeend',tile(r));
            previewArt(tip.querySelector('.media-art'),T,r);place();
        }
        return;
    }
    const img=tip.querySelector('img');
    img.onload=()=>{fields.unshift(['Dimensions',img.naturalWidth+' × '+img.naturalHeight]);place()};
    img.onerror=()=>{img.hidden=true;place()};
    img.src=url(p);
    if(/^jpe?g$/.test(ext(p)))fsx.photo_header(p).then(res=>{
        if(!res.ok||hoverRow!==el)return;
        fields.push(...photoFields(res.v));place();
    });
}
$('#panes').addEventListener('mousemove',e=>{
    const row=e.target.closest('.row');
    if(row===hoverRow)return;
    hideInfo();
    if(!S.tips||!row||e.buttons)return;
    row.querySelector('.nm')?.removeAttribute('title');row.removeAttribute('title');
    hoverRow=row;
    hoverTimer=setTimeout(()=>showInfo(row,e.clientX,e.clientY),525);
});
$('#panes').addEventListener('mouseleave',hideInfo);
for(const event of ['mousedown','keydown','scroll','blur'])addEventListener(event,hideInfo,true);
function slideshow(){
    const T=cur(A),pictures=T.rows.filter(r=>!r.dir&&IMG.test(ext(r.name)));
    if(!pictures.length)return toast('No supported pictures in this view');
    let i=Math.max(0,pictures.indexOf(T.rows[T.f])),timer;
    panel('Slideshow','<img id=slide alt=""><p id=caption></p>',`<button id=next>Next</button><button id=play>Pause</button><button id=previous>Previous</button>`);
    tool.classList.add('slideshow');
    function display(step){
        i=(i+pictures.length+step)%pictures.length;
        $('#slide').src=url(rp(T,pictures[i]));
        $('#caption').textContent=`${i+1} / ${pictures.length}   ·   ${pictures[i].name}`;
    }
    function play(){
        if(timer){clearInterval(timer);timer=null}
        else timer=setInterval(()=>display(1),4000);
        $('#play').textContent=timer?'Pause':'Play';
    }
    $('#next').onclick=()=>display(1);$('#previous').onclick=()=>display(-1);$('#play').onclick=play;
    tool.onkeydown=e=>{if(e.key==='ArrowLeft')display(-1);if(e.key==='ArrowRight')display(1)};
    tool.addEventListener('close',()=>{clearInterval(timer);tool.onkeydown=null;tool.classList.remove('slideshow')},{once:true});
    display(0);play();
}
