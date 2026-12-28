// Keep the thumbnails in memory only. Cache small PNG blobs rather than decoded
// full-size photographs. In-flight requests are shared across both file displays.
const mediaTypes=new Set(['aud','pic','vid']);
const isMedia=r=>!r.dir&&mediaTypes.has(kindOf(r.name));
const thumbnails=new Map(),inFlight=new Map(),waitingForArt=new Map();
let thumbBytes=0,activeDecodes=0;
function clearThumbnails(){
    thumbnails.clear();thumbBytes=0;
}
function autoMedia(i,T){
    if(!T.autoView||!S.mediaGrid||T.p==='::pc')return;
    const rows=T.q?T.rows:T.all;
    let media=0,files=0;
    const folders=[];
    for(const r of rows){
        if(r.dir){if(folders.length<5)folders.push(rp(T,r));continue}
        files++;if(isMedia(r))media++;
    }
    const library=PLACES.some(([name,p])=>['Pictures','Music','Videos'].includes(name)&&nk(T.p)===nk(p));
    if(library||(media>0&&media*2>=files&&media*3>=rows.length)){
        T.v=160;return;
    }
    // An artist directory can contain nothing but album folders.
    if(T.q||T.v||!folders.length||files>rows.length/3||parent(T.p)===T.p||
        PLACES.some(([name,p])=>name==='Home'&&nk(p)===nk(T.p)))return;
    const ticket=T.ticket;
    fsx.media_folders(folders).then(({ok,v})=>{
        if(!ok||!v||!T.autoView||!S.mediaGrid||T.ticket!==ticket||T.q||T.v||T.all!==rows)return;
        T.v=160;
        if(cur(i)===T)draw(i);
    });
}
function setAutoView(){
    const t=cur(A);
    t.autoView=true;t.v=0;t.st=0;
    autoMedia(A,t);vwSave(t);draw(A);
}

function tile(r,mini=false){
    if(!r.dir&&!isMedia(r))return fic(r);
    const kind=r.dir?'folder':kindOf(r.name);
    if(mini&&r.dir)return fic(r);
    return `<span class="media-art ${mini?'mini':''}" data-kind="${kind}">${fic(r)}</span>`;
}
function requestArt(p,r,side){
    const key=JSON.stringify([p,side,r.mtime,r.size,r.dir]);
    const hit=thumbnails.get(key);
    if(hit&&Date.now()<hit.expires){
        thumbnails.delete(key);thumbnails.set(key,hit);
        return Promise.resolve(hit);
    }
    if(inFlight.has(key))return inFlight.get(key);
    const work=fsx.thumbnail(p,side).then(res=>{
        const bytes=res.ok&&res.v?new Uint8Array(res.v):new Uint8Array();
        const kind=({97:'aud',105:'pic',118:'vid'})[bytes[0]];
        const blob=bytes.length>1?new Blob([bytes.subarray(1)],{type:'image/png'}):null;
        const value={kind,blob,expires:Date.now()+(blob?180000:15000)};
        thumbBytes-=thumbnails.get(key)?.blob?.size||0;
        thumbnails.set(key,value);thumbBytes+=blob?.size||0;
        while(thumbBytes>32*1024*1024||thumbnails.size>600){
            const first=thumbnails.keys().next().value;
            thumbBytes-=thumbnails.get(first).blob?.size||0;
            thumbnails.delete(first);
        }
        return value;
    }).finally(()=>inFlight.delete(key));
    inFlight.set(key,work);
    return work;
}
function fallbackArt(el,r){
    if(el.classList.contains('mini')||el.dataset.kind==='folder')return;
    let hash=0;
    for(const char of r.name)hash=(Math.imul(hash,31)+char.codePointAt(0))|0;
    el.style.setProperty('--hue',String(Math.abs(hash)%360));
    el.classList.add('missing-art');
    el.dataset.format=r.dir?'Album':ext(r.name).toUpperCase();
    el.title='No artwork or preview available';
}
function setArt(el,src,r,release=false){
    const img=new Image();
    img.alt='';img.draggable=false;img.decoding='async';
    const cleanup=()=>{if(release)URL.revokeObjectURL(src)};
    img.onload=()=>{
        cleanup();
        if(!el.isConnected)return;
        el.replaceChildren(img);el.classList.add('has-art');
    };
    img.onerror=()=>{cleanup();fallbackArt(el,r)};
    img.src=src;
}
async function loadArt(el,T,r,side){
    const p=rp(T,r);
    const {kind,blob}=await requestArt(p,r,side);
    if(!el.isConnected)return;
    if(kind)el.dataset.kind=kind;
    if(blob)return setArt(el,URL.createObjectURL(blob),r,true);
    if(r.dir&&kind){
        el.innerHTML=ic(KI[kind],'fi k-'+kind);
    }else if(!r.dir&&IMG.test(ext(r.name))){
        return setArt(el,url(p),r);
    }else if(!r.dir&&VID.test(ext(r.name))&&!el.classList.contains('mini')){
        await videoPoster(el,url(p));
    }
    if(!el.classList.contains('has-art'))fallbackArt(el,r);
}
// Some WebView2 codecs work even when Windows has no Shell thumbnail handler.
// Seek one muted frame, release the stream immediately and never start playback.
function videoPoster(el,src){
    return new Promise(resolve=>{
        const video=document.createElement('video');
        video.muted=true;video.preload='metadata';video.playsInline=true;
        const end=()=>{
            clearTimeout(timeout);
            video.onloadedmetadata=video.onseeked=video.onerror=null;
            video.removeAttribute('src');video.load();resolve();
        };
        const timeout=setTimeout(end,6000);
        video.onerror=end;
        video.onloadedmetadata=()=>{
            if(!video.videoWidth||!Number.isFinite(video.duration))return end();
            video.currentTime=Math.min(2,video.duration*.15);
        };
        video.onseeked=()=>{
            try{
                if(!el.isConnected)return;
                const canvas=document.createElement('canvas'),scale=Math.min(1,512/Math.max(video.videoWidth,video.videoHeight));
                canvas.width=Math.round(video.videoWidth*scale);canvas.height=Math.round(video.videoHeight*scale);
                canvas.getContext('2d').drawImage(video,0,0,canvas.width,canvas.height);
                el.replaceChildren(canvas);el.classList.add('has-art');
            }finally{end()}
        };
        video.src=src;
    });
}
function pumpArt(){
    while(activeDecodes<4&&waitingForArt.size){
        const [el,work]=waitingForArt.entries().next().value;
        waitingForArt.delete(el);
        if(!el.isConnected)continue;
        activeDecodes++;
        const [T,r,side,observer]=work;
        observer?.unobserve(el);
        loadArt(el,T,r,side).catch(()=>{}).finally(()=>{activeDecodes--;pumpArt()});
    }
}
function previewArt(el,T,r){
    waitingForArt.set(el,[T,r,512]);pumpArt();
}
function observeMedia(pane,T,L){
    const observer=new IntersectionObserver(entries=>{
        if(pane._art!==observer)return;
        for(const {target:el,isIntersecting} of entries){
            if(!isIntersecting){waitingForArt.delete(el);continue}
            const r=T.rows[+el.closest('.row').dataset.n];
            if(!r||!el.isConnected)continue;
            const side=!T.v?64:T.v<=96?144:T.v<=160?256:512;
            waitingForArt.set(el,[T,r,side,observer]);
        }
        pumpArt();
    },{root:L,rootMargin:'100px 0px'});
    pane._art=observer;
}
function watchRows(pane,fragment){
    for(const el of fragment.querySelectorAll('.media-art'))pane._art.observe(el);
}
