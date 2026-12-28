function commandState(T){
    const pc=T.p==='::pc';
    for(const b of document.querySelectorAll('#top [data-a],#actions [data-a]')){
        b.disabled=pc||(!['paste','mk'].includes(b.dataset.a)&&!T.sel.size);
    }
    for(const b of document.querySelectorAll('[data-m=new],[data-m=sort],[data-cmd=props],[data-cmd=slide],[data-display]')){
        b.disabled=pc;
        if(b.hasAttribute('data-display'))b.classList.toggle('on',!pc&&!!Number(b.dataset.display)===!!T.v);
    }
    $('[data-m=archives]').disabled=pc||!T.sel.size;
}
function paneStats(T,disk,selectedSize){
    if(T.stats?.rows!==T.rows){
        let folders=0,size=0;
        const types=new Map();
        for(const r of T.rows){
            if(r.dir){folders++;continue}
            size+=r.size;
            const key=ext(r.name);
            if(key)types.set(key,(types.get(key)||0)+1);
        }
        const summary=[...types].sort((a,b)=>b[1]-a[1]).slice(0,2).map(([key,n])=>n+' '+key).join(', ');
        T.stats={rows:T.rows,folders,size,summary};
    }
    const {folders,size}=T.stats;
    let selectedDirs=0;
    for(const n of T.sel)if(T.rows[n]?.dir)selectedDirs++;
    const usage=disk?Math.round((1-disk.free/disk.total)*100):0;
    return `<span title="Selected folders / total folders">${ic('folder','fi k-dir')}${selectedDirs} / ${folders}</span>
        <span title="Selected files / total files">${ic('file')}${T.sel.size-selectedDirs} / ${T.rows.length-folders}</span>
        ${T.stats.summary?`<span class=summary title="Most common file types">${esc(T.stats.summary)}</span>`:''}
        ${T.hiddenCount?`<span class=hidden-count title="Show hidden files (Ctrl+H)" data-hidden>${T.hiddenCount} hidden</span>`:''}
        <span class=bytes title="Selected size / total file size">${fmt(selectedSize)} / ${fmt(size)}</span>
        ${disk?`<span class=fr title="${fmt(disk.free)} free of ${fmt(disk.total)}">${fmt(disk.free)} free<i class=bar><i style="width:${usage}%" class="${usage>90?'hi':''}"></i></i></span>`:''}`;
}
function paneClick(e){
    const i=+e.target.closest('.pane').id[1];
    if(e.target.closest('[data-home]'))go(i,PLACES.find(([n])=>n==='Home')?.[1]||'::pc');
    else if(e.target.closest('[data-other]'))go(1-i,cur(i).p);
    else if(e.target.closest('[data-hidden]'))hidToggle();
    else if(e.target.closest('[data-pathmenu]')){
        const b=e.target.closest('button').getBoundingClientRect();
        const paths=[...new Set([...cur(i).back.slice(-8).reverse(),...PIN,...PLACES.map(([,p])=>p)])];
        menu(b.left-200,b.bottom,paths.map(p=>({l:p==='::pc'?'This PC':p,i:'folder',f:()=>go(i,p)})),true);
    }else return false;
    return true;
}
function renderFavorites(){
    $('#favbar').hidden=!S.favbar;
    $('#favbar').innerHTML=`<div class=pins>${PIN.length?PIN.map(p=>`<button class=barPin data-p="${esc(p)}" title="${esc(p)}">${ic('folder','fi k-dir')}${esc(base(p))}</button>`).join(''):'<span>Favorites bar</span><em>Drop folders here to pin them</em>'}</div>
    <button class=opbtn data-m=favorites>${ic('star')}Favorites${ic('dn','dn')}</button><button class=opbtn data-m=quick>${ic('folder','fi k-dir')}Quick access${ic('dn','dn')}</button>`;
}
async function pinFolders(paths){
    let n=0;
    for(const p of paths){
        if(!isPinned(p)&&(await fsx.list(p)).ok){PIN.push(p);n++}
    }
    if(!n)return toast('Drop folders that are not already pinned');
    pinSave();updateHome();toast('Pinned '+n+' folders',1);
}
$('#favbar').onclick=e=>{
    const b=e.target.closest('.barPin');
    if(b)go(A,b.dataset.p);
};
$('#favbar').oncontextmenu=e=>{
    const b=e.target.closest('.barPin');
    if(!b)return;
    e.preventDefault();e.stopPropagation();
    const p=b.dataset.p;
    menu(e.clientX,e.clientY,[{l:'Open in new tab',f:()=>newTab(A,p)},...pinActions(p),{l:'Unpin',f:()=>pinToggle(p)}],true);
};
$('#actions').onclick=e=>{
    const cmd=e.target.closest('[data-cmd]')?.dataset.cmd;
    if(cmd==='props')ops.props();
    if(cmd==='slide')slideshow();
    if(cmd==='help'){sOpen();$('#sv .ks').scrollIntoView()}
};
$('#top').onclick=e=>{
    const b=e.target.closest('[data-display]');
    if(b)viewSet(A,+b.dataset.display);
};
Object.assign(CMDM,{
    file:T=>[{l:'New window',k:'Ctrl+N',f:()=>newWindow(T.p)},{l:'New tab',k:'Ctrl+T',f:()=>newTab(A,T.p)},
        {l:'Reopen closed tab',k:'Ctrl+Shift+T',d:!CLOSED.length,f:reopenTab},'-',
        {l:'New',sub:CMDM.new(),d:T.p==='::pc'},{l:'Open terminal here',d:T.p==='::pc',f:ops.term},
        {l:'Properties',d:T.p==='::pc',f:()=>ops.props()},{l:'Close tab',k:'Ctrl+W',d:panes[A].tabs.length<2||T.locked,f:()=>closeTab(A,panes[A].t)}],
    edit:T=>[
        {l:'Undo',d:!UNDO.length,k:'Ctrl+Z',f:()=>undoRun()},{l:'Redo',d:!REDO.length,k:'Ctrl+Y',f:()=>undoRun(1)},'-',
        {l:'Cut',k:'Ctrl+X',d:!T.sel.size,f:ops.clipcut},{l:'Copy',k:'Ctrl+C',d:!T.sel.size,f:ops.clipcopy},
        {l:'Paste',k:'Ctrl+V',d:T.p==='::pc',f:ops.paste},{l:'Copy as path',d:T.p==='::pc',k:'Ctrl+Shift+C',f:ops.cpathq},'-',
        {l:'Select all',k:'Ctrl+A',d:!T.rows.length,f:ops.all},{l:'Select none',d:!T.sel.size,f:ops.none},
        {l:'Invert selection',k:'Ctrl+I',d:!T.rows.length,f:ops.inv},{l:'Select by pattern…',d:!T.rows.length,f:ops.pat}],
    folder:T=>[
        {l:'This PC',f:ops.pc},{l:'Refresh',k:'Ctrl+R',f:reload},
        {l:'Show this folder in the other pane',d:!S.dual,f:ops.mirror},
        {l:'Open in Explorer',d:T.p==='::pc',f:()=>fsx.open(T.p)},
        {l:'Reveal in tree',k:'Ctrl+Shift+E',f:revealTree},
        {l:'Calculate folder sizes',d:!T.rows.some(r=>r.dir),f:ops.dsz},
        {l:'Flat view',c:T.q==='kind:file',d:T.p==='::pc',f:()=>T.q?clearSearch(A):ops.flat()}],
    layout:T=>[
        {l:'Side by side',i:'panes',c:S.dual&&!S.stacked,f:()=>{S.stacked=false;S.dual=true;sChanged('dual')}},
        {l:'Stacked',c:S.dual&&S.stacked,f:()=>{S.stacked=true;S.dual=true;sChanged('dual')}},
        {l:'Single pane',c:!S.dual,f:()=>{S.dual=false;sChanged('dual')}},
        {l:'Swap panes',d:!S.dual,f:ops.swap},
        {l:'Link navigation',i:'link',c:!!linkRoots,d:!S.dual||[T,cur(1-A)].some(t=>!t||t.locked||t.p==='::pc'),f:toggleLink},
        {l:'Balance panes',d:!S.dual,f:()=>{LY.split=.5;layApply();laySave()}},'-',
        {l:'Navigation pane',c:S.sidebar,f:()=>$('#bs').click()},
        {l:'Favorites bar',c:S.favbar,f:()=>{S.favbar=!S.favbar;sChanged('favbar');renderFavorites()}},
        {l:'Tabs at bottom',c:S.bottomTabs,f:()=>{S.bottomTabs=!S.bottomTabs;sChanged('bottomTabs')}}],
    archives:T=>[{l:'Compress to ZIP',f:ops.zip},
        ...(T.sel.size===1&&ext(sp(T)[0])==='zip'?[{l:'Extract here',f:ops.unzip}]:[]),
        {l:'WinRAR',sub:fileMenu(T).find(it=>it.l==='WinRAR').sub}],
    favorites:T=>[{l:'Favorite files',i:'star',f:()=>library('favorites')},
        {l:'Collections',i:'group',f:()=>showCollections()},
        ...(S.recent?[{l:'Recent files',i:'recent',f:()=>library('recent')}]:[]),
        {l:isPinned(T.p)?'Unpin this folder':'Pin this folder',d:T.p==='::pc',f:()=>pinToggle(T.p)},'-',
        ...PIN.map(p=>({l:base(p),i:'folder',f:()=>go(A,p)}))],
    quick:()=>[{l:'This PC',f:ops.pc},...PLACES.map(([n,p])=>({l:n,i:PIC[n],f:()=>go(A,p)})),'-',
        ...DRIVES.map(d=>({l:drv(d),i:'drive',f:()=>go(A,d.p)})),'-',
        {l:'Network',i:'network',f:()=>shellFolder('network')},{l:'Recycle Bin',i:'trash',f:()=>shellFolder('bin')}]
});
