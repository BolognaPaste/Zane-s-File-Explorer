/* Workspace preferences are shared by the sidebar, tab menus and This PC. */
let secondaryWindow=false;
const readList=key=>{
    try {
        const list=JSON.parse(localStorage.getItem('vo.'+key));
        if(Array.isArray(list))return list;
    }catch{}
    return [];
};
function storeList(key,list){
    try{localStorage.setItem('vo.'+key,JSON.stringify(list))}
    catch{toast('Could not save this preference')}
}
const pathsFor=key=>readList(key).filter(p=>typeof p==='string'&&p);
let favorites=pathsFor('favorites'),recent=S.recent?pathsFor('recent'):[],
    collapsed=new Set(pathsFor('collapsed')),groups=readList('groups'),
    searches=readList('searches');
const colors={Blue:'#4086ee',Green:'#25a680',Orange:'#ed8b37',Purple:'#9865e8',Rose:'#e15e85'};
const labels=new Map(readList('labels').filter(x=>Array.isArray(x)&&Object.hasOwn(colors,x[1])));
Object.assign(IC,{
    lock:'<rect x="5" y="10" width="14" height="11" rx="2"/><path d="M8 10V7a4 4 0 0 1 8 0v3m-4 5v2"/>',
    recent:'<path d="M3 5v5h5M3 10a9 9 0 1 1 1 7M12 7v6l3 2"/>',
    network:'<rect x="8" y="3" width="8" height="6" rx="1"/><path d="M12 9v4M5 16v-3h14v3"/><rect x="2" y="16" width="6" height="5" rx="1"/><rect x="16" y="16" width="6" height="5" rx="1"/>'
});
function applyAppearance(){
    const root=document.documentElement;
    $('#favbar').hidden=!S.favbar;
    if(!S.dual)linkRoots=null;
    root.classList.toggle('modern',!S.classic);
    if(S.classic&&!root.style.getPropertyValue('--st1'))stars();
    root.classList.toggle('dual',S.dual);
    root.classList.toggle('bottom-tabs',S.bottomTabs);
    root.classList.toggle('striped',S.striped);
    root.classList.toggle('no-side',!S.sidebar);
    $('#side').hidden=$('#g1').hidden=!S.sidebar;
    for(const [id,state] of [['bs',S.sidebar],['bp',S.prev],['split',S.dual]]){
        const b=$('#'+id);
        b.setAttribute('aria-pressed',state);
        b.classList.toggle('on',state);
    }
}
function isStacked(){return document.documentElement.classList.contains('stacked')}
function applyLayout(){
    const root=document.documentElement,panels=$('#panes');
    const horizontal=S.dual&&!S.stacked;
    const side=S.sidebar?Math.min(innerWidth*(horizontal?.21:.28),LY.side):0;
    const preview=S.prev?Math.min(innerWidth*(horizontal?.24:.31),LY.preview):0;
    const width=innerWidth-side-preview-15;
    const stack=S.dual&&S.stacked;
    root.classList.toggle('stacked',stack);
    root.style.setProperty('--sw',side+'px');
    root.style.setProperty('--pw',preview+'px');
    const minimum=Math.min(.48,stack?210/innerHeight:290/Math.max(1,width));
    const split=Math.round(1000*Math.max(minimum,Math.min(1-minimum,LY.split)));
    const tracks=split+'fr 5px '+(1000-split)+'fr';
    panels.style.gridTemplateRows=stack?tracks:'minmax(0,1fr)';
    panels.style.gridTemplateColumns=S.dual&&!stack?tracks:'minmax(0,1fr)';
    $('#g2').style.display=S.dual?'':'none';
}
addEventListener('resize',applyLayout);
function toggleDual(){
    unlinkPanes();
    S.dual=!S.dual;
    sChanged('dual');
}
$('#split').onclick=toggleDual;
function togglePreview(details){
    S.prev=!S.prev||details!==S.details;
    S.details=details;
    sChanged('prev');
    prev();
}
function labelDot(p){
    const label=labels.get(nk(p));
    return label?`<i class=dot title="${label}" style="background:${colors[label]}"></i>`:'';
}
function labelSelection(paths,color){
    for(const p of paths)color?labels.set(nk(p),color):labels.delete(nk(p));
    storeList('labels',[...labels]);
    redraw();
}
function redraw(){
    for(const i of [0,1])if(cur(i)?.p){cur(i).ns=1;draw(i)}
    sideRender();
}
function updateHome(){
    for(const i of [0,1])if(cur(i)?.p==='::pc')draw(i);
    sideRender();
}
function clearRecent(){
    recent=[];
    storeList('recent',recent);
    updateHome();
}
async function launchFile(p,exe){
    const result=await (exe?fsx.openapp(exe,p):fsx.open(p));
    if(result.ok&&S.recent){
        recent=[p,...recent.filter(x=>nk(x)!==nk(p))].slice(0,60);
        storeList('recent',recent);
        updateHome();
    }
    if(!result.ok)toast(result.e);
    return result;
}
function favoriteFile(p){
    const active=favorites.some(x=>nk(x)===nk(p));
    favorites=active?favorites.filter(x=>nk(x)!==nk(p)):[...favorites,p];
    storeList('favorites',favorites);
    updateHome();
}
function reveal(p){
    go(A,parent(p),true,{s:new Set([nk(p)]),f:nk(p)});
}

// Column order and widths are independent. Keep the name column first for in-place rename.
const titles={name:'Name',size:'Size',type:'Type',mtime:'Date modified',ctime:'Date created',extension:'Extension',attributes:'Attributes',location:'Folder path'};
const defaults=['name','size','type','mtime','attributes'];
let visibleCols=[...new Set(pathsFor('columns').filter(k=>Object.hasOwn(titles,k)))];
if(visibleCols[0]!=='name')visibleCols=defaults.slice();
function columnTitles(){return visibleCols.map(k=>[k,titles[k]])}
function applyColumns(r){
    document.documentElement.classList.toggle('auto-cols',
        visibleCols.join()===defaults.join()&&visibleCols.every(k=>W[k]===CD[k]));
    r.setProperty('--gc',visibleCols.map(k=>W[k]?W[k]+'px':'minmax(150px,1fr)').join(' '));
    r.setProperty('--tw',visibleCols.reduce((sum,k)=>sum+(W[k]||150),16)+'px');
}
function saveColumns(){
    storeList('columns',visibleCols);
    colApply();
    redraw();
}
function resetColumns(){
    visibleCols=defaults.slice();
    Object.assign(W,CD);
    colSave();
    saveColumns();
}
function columnItems(){
    return CK.map(k=>({l:titles[k],c:visibleCols.includes(k),d:k==='name',f:()=>{
        visibleCols=visibleCols.includes(k)?visibleCols.filter(x=>x!==k):[...visibleCols,k];
        saveColumns();
    }})).concat(['-',{l:'Fit all columns',k:'Ctrl++',f:fitAll},{l:'Choose columns…',f:columnDialog},{l:'Reset columns',f:resetColumns}]);
}
function fitAll(){
    if(cur(A).v||cur(A).p==='::pc'||!cur(A).rows.length)return;
    for(const k of visibleCols){colFit(k,A);W[k]=Math.max(W[k],titles[k].length*8+32)}
    colSave();colApply();
}
function attrText(r){return [r.hidden?'Hidden':'',r.readonly?'Read-only':''].filter(Boolean).join(', ')}
function compareRows(a,b,k){
    const value=r=>k==='attributes'?attrText(r):k==='location'?r.sub||'':k==='extension'?(r.dir?'':ext(r.name)):k==='type'?typeName(r):r.name;
    return (['size','ctime','mtime'].includes(k)?(a[k]||0)-(b[k]||0):NC.compare(value(a),value(b)))||NC.compare(a.name,b.name);
}
function cells(T,r){
    let html='';
    for(let i=1;i<visibleCols.length;i++){
        const k=visibleCols[i];
        if(k==='size')html+=`<span class=sz>${r.dir&&!r.dsz?'':fmt(r.size)}</span>`;
        else if(k==='mtime'||k==='ctime')html+=`<span class=dt>${whenS(r[k])}</span>`;
        else {
            const value=k==='type'?typeName(r):k==='attributes'?attrText(r):k==='extension'?(r.dir?'':ext(r.name)):r.sub?join(T.p,r.sub):T.p;
            html+=`<span class=ty title="${esc(value)}">${esc(value)}</span>`;
        }
    }
    return html;
}

const placeColors={Desktop:'#478bef',Downloads:'#1eac94',Documents:'#6481df',Pictures:'#9568db',Music:'#e46b90',Videos:'#e68b44',Home:'#6888a3'};
function folderArt(n){
    const color=placeColors[n]||'#e5a32c';
    return `<svg class=folder-art viewBox="0 0 64 54" style="color:${color}" aria-hidden="true">
    <path fill="currentColor" d="M3 10Q3 4 9 4H24L31 10H54Q60 10 60 16V43H3Z"/>
    <rect x="8" y="13" width="47" height="30" rx="3" fill="#fff" opacity=".78"/>
    <path fill="currentColor" d="M2 22Q2 18 6 18H58Q63 18 62 23L59 45Q58 50 53 50H11Q6 50 5 45Z"/>
    <path fill="white" opacity=".15" d="M2 22Q2 18 6 18H58Q63 18 62 23L59 45Q58 50 53 50H11Q6 50 5 45Z"/>
    <g transform="translate(21 23) scale(.9)" stroke="white" fill="none" stroke-width="2" stroke-linejoin="round" stroke-linecap="round">${IC[PIC[n]||'folder']}</g></svg>`;
}
function driveArt(){
    return `<svg class=drive-art viewBox="0 0 64 50" aria-hidden="true"><path d="M4 30 12 9Q13 6 17 6H47Q51 6 52 9L60 30Z" fill="#acbcd1"/><rect x="3" y="27" width="58" height="17" rx="5" fill="#637795"/><path stroke="#dfe7f4" stroke-linecap="round" stroke-width="3" d="M11 35h19"/><circle cx="51" cy="35" r="2.5" fill="#6bf1bb"/></svg>`;
}
function homeHtml(v){
    const pins=PIN.map(p=>[base(p),p]);
    const places=[...pins,...v.places.filter(([n,p])=>n!=='Home'&&!isPinned(p))];
    const files=recent.slice(0,8);
    const tile=([n,p])=>`<button class=pcc data-go="${esc(p)}" title="${esc(p)}">${folderArt(n)}<span class=pct><b>${esc(n)}</b></span></button>`;
    const drive=d=>{
        const percent=d.total?Math.min(100,Math.max(0,100-d.free/d.total*100)):0;
        return `<button class="pcc disk" data-go="${esc(d.p)}">${driveArt()}<span class=pct><b>${esc(drv(d))}</b>${d.total?`<span class=bar><i class="${percent>90?'hi':''}" style="width:${percent}%"></i></span><small>${fmt(d.free)} free of ${fmt(d.total)}</small>`:'<small>Capacity unavailable</small>'}</span></button>`;
    };
    return `<div class=home-head><h2>This PC</h2><button class=quiet data-a=graph title="Ctrl+G">${ic('graph')}Graph view</button></div>
        <h3>Quick access</h3><div class=pcg>${places.map(tile).join('')}</div>
        <h3>Devices and drives</h3><div class="pcg disks">${v.drives.map(drive).join('')}</div>
        ${S.recent?`<h3>Recent files ${files.length?'<button class=quiet data-library=recent>View all</button>':''}</h3>
        ${files.length?files.map(p=>`<button class=recent-row data-recent="${esc(p)}" title="${esc(p)}">${fic({name:base(p)})}<span>${esc(base(p))}</span><small>${esc(parent(p))}</small></button>`).join(''):`<div class=recent-empty>${ic('recent')}Files you open here will appear in this list.</div>`}`:''}
        <div class=no-results hidden>No matches on This PC</div>`;
}
$('#panes').addEventListener('click',e=>{
    const b=e.target.closest('[data-recent],[data-library]');
    if(b?.dataset.recent)launchFile(b.dataset.recent);
    else if(b)library(b.dataset.library);
});
function renderSidebar(it,dr){
    const action=(id,label,icon)=>`<button class=side-action data-library="${id}">${ic(icon)}<span class=sl>${esc(label)}</span></button>`;
    const section=(name,html)=>html?`<section><button class=section-title aria-expanded="${!collapsed.has(name)}" data-section="${name}">${name}${ic('chev')}</button><div ${collapsed.has(name)?'hidden':''}>${html}</div></section>`:'';
    const known=PLACES.filter(([name,p])=>name!=='Home'&&!isPinned(p));
    const home=PLACES.find(([n])=>n==='Home');
    $('#side').innerHTML=`<div class=nav-main>${it('::pc','This PC','place',0,'pc')}${home?it(home[1],'Home','place',0,'home'):''}${action('favorites','Favorites','star')}${S.recent?action('recent','Recent','recent'):''}</div>`+
        section('Quick access',PIN.map(p=>it(p,base(p),'pin')).join('')+known.map(([n,p])=>it(p,n,'place',0,PIC[n])).join(''))+
        section('Drives',DRIVES.map(dr).join(''))+
        section('Saved', (collections.length?action('collections','Collections','folder'):'')+(groups.length?action('groups','Tab groups','group'):'')+(searches.length?action('searches','Searches','search'):''))+
        `<div class=nav-bottom>${action('network','Network','network')}${action('bin','Recycle Bin','trash')}</div>`;
}
function sideClick(e){
    const section=e.target.closest('[data-section]')?.dataset.section;
    if(section){
        collapsed.has(section)?collapsed.delete(section):collapsed.add(section);
        storeList('collapsed',[...collapsed]);sideRender();return true;
    }
    const id=e.target.closest('[data-library]')?.dataset.library;
    if(!id)return false;
    if(id==='collections')showCollections();
    else if(id==='network'||id==='bin')shellFolder(id);
    else library(id);
    return true;
}
async function shellFolder(id){
    const r=await fsx.open(id==='network'?'shell:NetworkPlacesFolder':'shell:RecycleBinFolder');
    if(!r.ok)toast(r.e);
}
function sideContext(e,x,y){
    const recentFile=e.target.closest('[data-recent]')?.dataset.recent;
    if(recentFile){menu(x,y,referenceItems(recentFile,'recent'),true);return true}
    return false;
}
function pinActions(p){
    const i=PIN.findIndex(x=>nk(x)===nk(p));
    if(i<0)return [];
    return [-1,1].map(dir=>({l:dir<0?'Move pin up':'Move pin down',d:!PIN[i+dir],f:()=>{
        [PIN[i],PIN[i+dir]]=[PIN[i+dir],PIN[i]];
        pinSave();updateHome();
    }}));
}
async function revealTree(){
    if(!S.sidebar)$('#bs').click();
    const path=cur(A).p;
    const drive=DRIVES.find(d=>path.toLowerCase().startsWith(d.p.toLowerCase()));
    if(!drive)return;
    collapsed.delete('Drives');
    storeList('collapsed',[...collapsed]);
    let p=drive.p;
    for(const part of path.slice(p.length).split(/[\\/]/).filter(Boolean)){
        if(!(await treeLoad(p)).ok)break;
        TREE.add(nk(p));p=join(p,part);
    }
    sideRender();
    [...document.querySelectorAll('#side .si.cur')].at(-1)?.scrollIntoView({block:'nearest'});
}
function tabOptions(t){
    return {alias:typeof t.alias==='string'?t.alias:'',locked:t.locked===true,color:Object.hasOwn(colors,t.color)?t.color:''};
}
function validTabs(list){
    return list.map(t=>typeof t==='string'?{p:t}:t).filter(t=>typeof t?.p==='string'&&t.p);
}
function tabColor(t){return colors[t.color]||'var(--act)'}
function moveTab(i,k,j,dest){
    const P=panes[i],Q=panes[j];
    if(!P.tabs[k]||(i!==j&&P.tabs.length===1))return;
    const current=cur(i),[tab]=P.tabs.splice(k,1);
    Q.tabs.splice(dest,0,tab);
    if(i!==j){
        P.t=Math.max(0,P.tabs.indexOf(current));draw(i);
    }
    Q.t=Q.tabs.indexOf(tab);draw(j);setA(j);
}
function closeOthers(i,keep,after){
    const P=panes[i];
    P.tabs=P.tabs.filter((t,k)=>{
        if(t===keep||t.locked||k<=after)return true;
        stopSearch(t);CLOSED.push({i,p:t.p,...tabOptions(t)});return false;
    });
    CLOSED.splice(0,Math.max(0,CLOSED.length-20));
    P.t=P.tabs.indexOf(keep);tabShow(i);
}
function tabItems(i,k){
    const P=panes[i],t=P.tabs[k],last=P.tabs.length-1;
    return [
        {l:'New tab',k:'Ctrl+T',f:()=>newTab(i,t.p)},
        {l:'Duplicate tab',f:()=>newTab(i,t.p,false,{...t,locked:false})},
        {l:'Open in new window',k:'Ctrl+N',f:()=>newWindow(t.p)},
        {l:'Rename tab…',i:'ren',f:async()=>{
            const name=await ask('Tab name',t.alias||base(t.p));
            if(name){t.alias=name;draw(i)}
        }},
        ...(t.alias?[{l:'Restore folder name',f:()=>{t.alias='';draw(i)}}]:[]),
        {l:'Tab color',sub:colorOptions(t.color,color=>{t.color=color;draw(i)})},
        {l:t.locked?'Unlock tab':'Lock tab',i:'lock',f:()=>{t.locked=!t.locked;draw(i)}},
        {l:'Move tab',sub:[
            {l:'Left',d:!k,f:()=>moveTab(i,k,i,k-1)},{l:'Right',d:k===last,f:()=>moveTab(i,k,i,k+1)},
            {l:'To other pane',d:!S.dual||!last,f:()=>moveTab(i,k,1-i,panes[1-i].tabs.length)}
        ]},'-',
        {l:'Save tabs as group…',f:saveGroup},
        {l:'Open tab group…',d:!groups.length,f:()=>library('groups')},'-',
        {l:'Reopen closed tab',k:'Ctrl+Shift+T',d:!CLOSED.length,f:reopenTab},
        {l:'Close tabs to the right',d:k===last,f:()=>closeOthers(i,t,k)},
        {l:'Close other tabs',d:!last,f:()=>closeOthers(i,t,-1)},
        {l:'Close tab',k:'Ctrl+W',d:!last||t.locked,f:()=>closeTab(i,k)}
    ];
}
function colorOptions(current,apply){
    return ['',...Object.keys(colors)].map(color=>({l:color||'None',c:color===(current||''),f:()=>apply(color)}));
}
async function saveGroup(){
    const name=await ask('Save tabs in this pane as a group','');
    if(!name)return;
    const tabs=panes[A].tabs.map(t=>({p:t.p,...tabOptions(t)}));
    groups.push({name,tabs});
    storeList('groups',groups);sideRender();
}
async function newWindow(dir){
    const result=await fsx.new_window(dir);
    if(!result.ok)toast(result.e);
}
// Use pointer movement for tab sorting. Tauri intercepts native HTML drops for files.
let movingTab;
$('#panes').addEventListener('mousedown',e=>{
    const el=e.target.closest('.tab[data-k]');
    if(!el||e.button!==0||e.target.closest('[data-x]'))return;
    movingTab={el,x:e.clientX,y:e.clientY};
});
addEventListener('mousemove',e=>{
    const m=movingTab;
    if(!m||Math.hypot(e.clientX-m.x,e.clientY-m.y)<6)return;
    m.over?.classList.remove('insert');
    m.over=e.target.closest('.tab');
    m.over?.classList.add('insert');
});
addEventListener('mouseup',()=>{
    const m=movingTab;movingTab=null;
    if(!m?.over)return;
    m.over.classList.remove('insert');
    if(!m.el.isConnected||m.el===m.over)return;
    const j=+m.over.closest('.pane').id[1];
    moveTab(+m.el.closest('.pane').id[1],+m.el.dataset.k,j,+(m.over.dataset.k??panes[j].tabs.length));
});
$('#panes').addEventListener('wheel',e=>{
    const tabs=e.target.closest('.tabs');
    if(tabs&&!e.ctrlKey)tabs.scrollLeft+=e.deltaY;
});

// Re-read on paste so a newer Windows clipboard always wins.
let clipboardWrite=Promise.resolve();
function writeFiles(cut){
    const p=sp(cur(A));
    if(!p.length)return;
    clipboardWrite=clipboardWrite.then(async()=>{
        const result=await fsx.files_clip(p,cut);
        if(!result.ok)return toast(result.e);
        CB={p,cut};cutShow();
        toast(`${p.length} ${cut?'cut':'copied'}`,1);
    });
}
async function pasteFiles(){
    const dest=cur(A).p;
    await clipboardWrite;
    const result=await fsx.files_read(null);
    if(!result.ok)return toast(result.e);
    const c=CB=result.v;
    if(!c?.p?.length){cutShow();return toast('No files on the clipboard')}
    if(c.cut&&!await ask(`Move ${c.p.length} item(s) to ${dest}?\n${c.p.slice(0,4).join('\n')}${c.p.length>4?'\n…':''}`))return;
    if(await transfer(c.cut?'move':'copy',c.p,dest)&&c.cut&&CB===c){
        const cleared=await fsx.files_read(c.p);
        CB=cleared.ok?cleared.v:null;
        cutShow();
    }
}
addEventListener('focus',async()=>{
    if(!CB?.cut)return;
    const r=await fsx.files_read(null);
    if(r.ok&&JSON.stringify(CB.p)!==JSON.stringify(r.v?.p)||r.ok&&!r.v?.cut){
        CB=null;cutShow();
    }
});
function filterMatch(r,f){
    if(!/[?*]/.test(f))return r.name.toLowerCase().includes(f);
    if(filterMatch.last!==f){
        filterMatch.pattern=new RegExp('^'+f.replace(/[.+^${}()|[\]\\]/g,'\\$&').replace(/\*/g,'.*').replace(/\?/g,'.')+'$','iu');
        filterMatch.last=f;
    }
    return filterMatch.pattern.test(r.name);
}
function beginSearch(T){
    T.sid??=++SID;
    T.pending=(T.counter||0)+1;T.counter=T.pending;
    if(T===cur(A))queryState(T);
    return T.pending;
}
function stopSearch(T){
    if(T.pending){
        fsx.stop_search(T.sid);T.pending=null;
        $('#toast').style.display='none';
    }
}
function queryState(T){
    const q=$('#qs'),pc=T.p==='::pc';
    q.placeholder=pc?'Search This PC shortcuts':'Search '+base(T.p);
    $('#qclear').hidden=!q.value&&!T.pending;
    $('#qfilter').disabled=pc;
    if(pc){
        const el=$('#p'+A+' .pc');
        if(!el)return;
        let hits=0;
        el.querySelectorAll('.pcc,.recent-row').forEach(b=>{
            b.hidden=!b.textContent.toLowerCase().includes(q.value.trim().toLowerCase());
            if(!b.hidden)hits++;
        });
        el.querySelector('.no-results').hidden=!!hits;
    }
}
$('#qclear').onclick=()=>{
    $('#qs').value='';clearSearch(A);queryState(cur(A));$('#qs').focus();
};
$('#qfilter').onclick=e=>{
    const b=e.currentTarget.getBoundingClientRect(),q=$('#qs');
    const add=s=>{q.value=(q.value.trim()+' '+s).trim();queryState(cur(A));q.focus()};
    menu(b.right-250,b.bottom+6,[
        {l:'Kind',sub:Object.keys(KD).concat(['file','folder']).map(k=>({l:k[0].toUpperCase()+k.slice(1),f:()=>add('kind:'+k)}))},
        {l:'Date modified',sub:['today','yesterday','week','month','year','30d'].map(k=>({l:k,f:()=>add('modified:'+k)}))},
        {l:'Size',sub:['<1MB','1MB..10MB','10MB..100MB','>100MB','>1GB'].map(k=>({l:k,f:()=>add('size:'+k)}))},
        {l:'Extension…',f:()=>add('ext:')},'-',
        {l:'Search subfolders',k:'Enter',d:!q.value,f:()=>runSearch(A,q.value)},
        {l:'Save search…',d:!q.value,f:saveSearch},
        {l:'Saved searches',d:!searches.length,f:()=>library('searches')}
    ],true);
};
async function saveSearch(){
    const p=cur(A).p,q=$('#qs').value.trim();
    if(!q)return;
    const parsed=parseQ(q);
    if(parsed.err)return toast(parsed.err);
    const name=await ask('Save this search',q);
    if(name){searches.push({name,p,q});storeList('searches',searches);sideRender()}
}
