const tool=$('#tool');
function panel(title,body,footer=''){
    if(tool.open)tool.close();
    tool.innerHTML=`<header><h2>${esc(title)}</h2><button class=ib data-close title="Close (Esc)">${ic('x')}</button></header>
        <div class=tool-content>${body}</div>${footer?`<menu>${footer}</menu>`:''}`;
    tool.onclick=e=>{if(e.target.closest('[data-close]'))tool.close()};
    tool.onchange=null;
    tool.showModal();
}
function columnDialog(){
    const order=[...visibleCols,...CK.filter(k=>!visibleCols.includes(k))];
    const active=new Set(visibleCols);
    panel('Choose columns','',`<button class=pri id=apply>Apply</button><button data-close>Cancel</button>`);
    function render(){
        $('#tool .tool-content').innerHTML=order.map((k,i)=>`<div class=tool-row>
            <label><input type=checkbox data-col="${k}" ${active.has(k)?'checked':''} ${!i?'disabled':''}>${titles[k]}</label>
            ${i?`<button data-shift="-1" data-at="${i}" ${i===1?'disabled':''}>Up</button><button data-shift="1" data-at="${i}" ${i===order.length-1?'disabled':''}>Down</button>`:''}</div>`).join('');
    }
    render();
    tool.onchange=e=>{const k=e.target.dataset.col;e.target.checked?active.add(k):active.delete(k)};
    $('#tool .tool-content').onclick=e=>{
        const {shift,at}=e.target.dataset;
        if(shift){order.splice(+at+Number(shift),0,...order.splice(+at,1));render()}
    };
    $('#apply').onclick=()=>{visibleCols=order.filter(k=>active.has(k));saveColumns();tool.close()};
}
function referenceItems(p,key){
    return [
        {l:'Open',f:()=>launchFile(p)},
        {l:'Open file location',f:()=>reveal(p)},
        {l:favorites.includes(p)?'Remove from Favorites':'Add to Favorites',i:'star',f:()=>favoriteFile(p)},
        {l:'Copy path',f:()=>fsx.clip(p)},
        ...(key==='recent'?[{l:'Remove from Recent',f:()=>{recent=recent.filter(x=>x!==p);storeList('recent',recent);updateHome()}}]:[])
    ];
}
function library(key){
    const list={recent,favorites,groups,searches}[key];
    const title={recent:'Recent files',favorites:'Favorites',groups:'Tab groups',searches:'Saved searches'}[key];
    const empty={recent:'Files you open here appear in Recent.',favorites:'Right-click a file and choose Add to Favorites.',groups:'Right-click a tab to save the tabs in that pane.',searches:'Use Search options to save a query.'};
    const entries=list.map((x,i)=>{
        const file=typeof x==='string',name=file?base(x):x.name,meta=file?parent(x):x.tabs?x.tabs.map(t=>t.alias||base(t.p)).join(' · '):x.p+' · '+x.q;
        return `<div class=tool-row data-entry=${i}>
            <button class=entry data-do=open>${file?fic({name}):ic(x.tabs?'group':'search')}<span>${esc(name)}<small>${esc(meta)}</small></span></button>
            ${file?`<button class=ib data-do=reveal title="Open file location">${ic('folder')}</button>`:''}
            <button class=ib data-do=remove title="Remove from ${title}">${ic('x')}</button></div>`;
    });
    panel(title,entries.join('')||`<p>${empty[key]}</p>`,key==='recent'&&list.length?'<button id=clearAll>Clear history</button>':'');
    if($('#clearAll'))$('#clearAll').onclick=()=>{tool.close();clearRecent()};
    $('#tool .tool-content').onclick=async e=>{
        const b=e.target.closest('[data-do]');if(!b)return;
        const i=+b.closest('[data-entry]').dataset.entry,x=list[i],op=b.dataset.do;
        if(op==='remove'){
            list.splice(i,1);storeList(key,list);updateHome();return library(key);
        }
        tool.close();
        const pane=A;
        if(op==='reveal')return reveal(x);
        if(typeof x==='string')return launchFile(x);
        if(x.tabs){for(const t of validTabs(x.tabs))await newTab(pane,t.p,false,t)}
        else if(await go(pane,x.p))runSearch(pane,x.q);
    };
}
function fileExtrasAdvanced(T,p){
    return [
        {l:'Show in Explorer',i:'ext',f:ops.show},
        ...(T.sel.size===1&&!T.rows[T.f].dir?[{l:'SHA-256 checksum…',f:()=>checksum(p)}]:[]),
        {l:'Copy to folder…',i:'copy',f:()=>chooseDestination('copy')},
        {l:'Move to folder…',i:'fwd',f:()=>chooseDestination('move')}
    ];
}
async function chooseDestination(op){
    const paths=sp(cur(A));
    const path=await ask(op==='copy'?'Copy to folder':'Move to folder',cur(A).p);
    if(!path)return;
    const folder=await fsx.list(path);
    if(!folder.ok)return toast(folder.e);
    await transfer(op,paths,path);
}
function fileExtras(T,p){
    const r=T.rows[T.f],one=T.sel.size===1,paths=sp(T);
    return [
        ...(one&&!r.dir?[{l:favorites.some(x=>nk(x)===nk(p))?'Remove from Favorites':'Add to Favorites',i:'star',f:()=>favoriteFile(p)}]:[]),
        ...(T.q&&one?[{l:'Open file location',i:'folder',f:()=>reveal(p)}]:[]),
        {l:'Color label',sub:colorOptions(labels.get(nk(p)),color=>labelSelection(paths,color))},
        '-'
    ];
}
async function checksum(p){
    toast('Calculating checksum…',1);
    const r=await fsx.checksum(p);
    if(!r.ok)return toast(r.e);
    $('#toast').style.display='none';
    if(await choose(`${base(p)}\nSHA-256\n${r.v}`,[['copy','Copy checksum']]))await fsx.clip(r.v);
}
function toolItems(T){
    const pc=T.p==='::pc';
    return [
        {l:'New window',k:'Ctrl+N',i:'plus',f:()=>newWindow(T.p)},
        {l:'Compare and sync…',i:'swap',d:pc||!S.dual||cur(1-A).p==='::pc',f:compareFolders},
        {l:'Find duplicates…',i:'copy',d:pc,f:duplicateScan},
        {l:'Saved items',i:'group',sub:[
            {l:'Collections…',f:()=>showCollections()},
            {l:'Save tabs as group…',i:'group',f:saveGroup},
            {l:'Tab groups…',i:'group',f:()=>library('groups')},
            {l:'Saved searches…',i:'search',f:()=>library('searches')}
        ]},
        {l:'Customize…',i:'gear',f:customize},
        {l:'Stack panes vertically',c:S.stacked,d:!S.dual,f:()=>{S.stacked=!S.stacked;sChanged('stacked')}}
    ];
}
async function duplicateScan(){
    const dir=cur(A).p,slot=++SID;
    panel('Find duplicates',`<p>Checking file sizes and SHA-256 hashes in ${esc(dir)} and its subfolders…</p>`, '<button data-close>Cancel</button>');
    const content=$('#tool .tool-content');
    const cancel=()=>fsx.stop_search(slot);
    tool.addEventListener('close',cancel,{once:true});
    const r=await fsx.duplicates(dir,S.hidden,slot);
    tool.removeEventListener('close',cancel);
    if(!tool.open||!content.isConnected)return;
    tool.close();
    if(!r.ok)return toast(r.e);
    const {groups,skipped}=r.v;
    const row=([size,files])=>`<h4>${fmt(size)} · ${files.length} identical hashes</h4>`+files.map(p=>`<button class=entry data-path="${esc(p)}" title="Open file location">${ic('folder')}<span>${esc(p)}</span></button>`).join('');
    panel('Duplicate files',`<p>${groups.length} groups in ${esc(dir)} · ${skipped} unreadable items skipped</p>
        ${groups.length?'<p>Choose a path to show it in its folder.</p>':''}${groups.map(row).join('')}`);
    $('#tool .tool-content').onclick=e=>{
        const b=e.target.closest('[data-path]');if(b){tool.close();reveal(b.dataset.path)}
    };
}
// Review only regular files directly inside each folder. Never replace a directory.
function comparePlan(left,right){
    const index=rows=>new Map(rows.map(r=>[r.name.toLowerCase(),r]));
    const a=index(left),b=index(right),plan=[];
    for(const key of new Set([...a.keys(),...b.keys()])){
        const src=a.get(key),dst=b.get(key);
        if(src?.dir||dst?.dir)continue;
        if(src&&dst&&src.size===dst.size&&src.mtime===dst.mtime)continue;
        const status=!src?'Destination only':!dst?'New file':src.mtime>dst.mtime?'Newer here':src.mtime<dst.mtime?'Older here':'Different size';
        plan.push({src,dst,status,checked:!!src&&(!dst||src.mtime>dst.mtime)});
    }
    return plan;
}
async function compareFolders(){
    const from=cur(A).p,to=cur(1-A).p;
    if(nk(from)===nk(to))return toast('Choose two different folders');
    const load=async()=>{
        const both=await Promise.all([fsx.list(from),fsx.list(to)]);
        const error=both.find(r=>!r.ok);
        if(error)throw Error(error.e);
        return both.map(r=>r.v.filter(f=>S.hidden||!f.hidden));
    };
    let rows;
    try{rows=comparePlan(...await load())}catch(err){return toast(err.message)}
    panel('Compare and sync',`<p>From ${esc(from)}<br>To ${esc(to)}</p><p>Compares files in these folders by size and modification time. Subfolders are excluded. Only new and newer files are checked. No deletions.</p>`+
        (rows.map(({src,dst,status,checked},i)=>`<label class=tool-row><input type=checkbox data-sync=${i} ${checked?'checked':''} ${src?'':'disabled'}><span>${esc((src||dst).name)}<small>${src?fmt(src.size)+' · '+when(src.mtime):'—'} → ${dst?fmt(dst.size)+' · '+when(dst.mtime):'—'}</small></span><strong>${status}</strong></label>`).join('')||'<p>No differences found.</p>'),
        `<button class=pri id=sync>Copy checked files</button><button data-close>Cancel</button>`);
    const checked=()=>[...tool.querySelectorAll('[data-sync]:checked')].map(b=>rows[b.dataset.sync]);
    tool.onchange=()=>$('#sync').disabled=!checked().length;
    tool.onchange();
    $('#sync').onclick=async()=>{
        const selected=checked();tool.close();
        try{
            const fresh=comparePlan(...await load());
            const snapshot=new Set(fresh.map(r=>JSON.stringify(r)));
            if(selected.some(r=>!snapshot.has(JSON.stringify(r))))return toast('Files changed. Compare again before copying.');
            await transfer('copy',selected.map(r=>join(from,r.src.name)),to);
        }catch(err){toast(err.message)}
    };
}

KS.push(['Ctrl+N / Ctrl+R','New window / refresh'],['Ctrl+D','Move selection to Recycle Bin'],['Ctrl+Plus','Fit all columns'],['Ctrl+Shift+E','Reveal current path in the tree'],['Ctrl+Shift+B / Ctrl+Shift+D','Toggle sidebar / dual panes'],['Alt+Shift+P','Details pane'],['* / Ctrl+I','Focus filter / invert selection'],['F11','Maximize or restore window'],['F5 / F6 / Backspace with Windows keys','Refresh / cycle focus / back']);
function extraKey(e,T,k,L,c,s,a){
    if(!c&&!a&&k==='F11')window.__TAURI__.window.getCurrentWindow().toggleMaximize().catch(toast);
    else if(c&&!s&&L==='n')newWindow(T.p);
    else if(c&&L==='r'||k==='F5'&&(S.windowsKeys||!S.dual)){clearThumbnails();reload()}
    else if(k==='F6'&&(S.windowsKeys||!S.dual))cycleFocus(s);
    else if(c&&s&&L==='b')$('#bs').click();
    else if(c&&s&&L==='d')toggleDual();
    else if(c&&s&&L==='e')revealTree();
    else if(a&&s&&L==='p')togglePreview(true);
    else if(k==='Backspace'&&!a&&!c&&S.windowsKeys)nav.back(A);
    else if(k==='*'&&!a&&!c){$('#qs').focus();$('#qs').select()}
    else if(T.p==='::pc')return false;
    else if(c&&(k==='+'||e.code==='NumpadAdd'||k==='='))fitAll();
    else if(c&&!s&&L==='d')ops.del();
    else if(c&&L==='i')ops.inv();
    else return false;
    return true;
}
function cycleFocus(reverse){
    const at=document.activeElement.id==='qs'?2:document.activeElement.matches('.adr')?1:0;
    const next=(at+(reverse?2:1))%3;
    document.activeElement.blur();
    if(next===1)addrEdit(A);
    if(next===2)$('#qs').focus();
}
// Escape closes a submenu first. Enter activates the focused command.
addEventListener('keydown',e=>{
    if(tool.open||$('#dlg').open||$('#rnd').open)return;
    const main=$('#cm'),sub=$('#cs');
    if(main.style.display!=='block'){
        if(e.key==='F6'&&(S.windowsKeys||!S.dual)&&e.target.matches('.adr,#qs')){
            cycleFocus(e.shiftKey);e.preventDefault();e.stopImmediatePropagation();
        }
        return;
    }
    const nested=sub.style.display==='block'&&sub.classList.contains('keyboard');
    const box=nested?sub:main,items=[...box.querySelectorAll('.mi:not(.dis)')];
    const old=box.querySelector('.highlight');
    const focus=item=>{old?.classList.remove('highlight');item?.classList.add('highlight');item?.scrollIntoView({block:'nearest'})};
    if(e.key==='Escape'||e.key==='ArrowLeft'){
        if(nested){sub.classList.remove('keyboard');sub.style.display='none'}else hide();
    }else if(e.key==='ArrowDown'||e.key==='ArrowUp'){
        const step=e.key==='ArrowDown'?1:-1;
        focus(items[old?(items.indexOf(old)+step+items.length)%items.length:step===1?0:items.length-1]);
    }else if(e.key==='Enter'||e.key==='ArrowRight'){
        const item=old||items[0];
        if(!nested&&item?.querySelector('kbd svg')){
            focus(item);item.dispatchEvent(new MouseEvent('mouseover',{bubbles:true}));
            sub.classList.add('keyboard');sub.querySelector('.mi:not(.dis)')?.classList.add('highlight');
        }else if(e.key==='Enter')item?.click();
    }else {hide();return}
    e.preventDefault();e.stopImmediatePropagation();
},true);
