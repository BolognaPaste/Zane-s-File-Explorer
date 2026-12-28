// Named collections contain references only. Removing an entry never deletes the source.
const collections=readList('collections').filter(c=>c&&typeof c.name==='string'&&Array.isArray(c.entries));
function saveCollections(){
    storeList('collections',collections);
    sideRender();
}
function collectionItems(T){
    const entries=[...T.sel].map(n=>({p:rp(T,T.rows[n]),dir:T.rows[n].dir}));
    const add=c=>{
        const have=new Set(c.entries.map(t=>nk(t.p)));
        c.entries.push(...entries.filter(t=>!have.has(nk(t.p))));
        saveCollections();
        toast('Saved to '+c.name,1);
    };
    return [
        {l:'New collection…',i:'plus',f:async()=>{
            const name=await ask('Name this collection','');
            if(!name)return;
            const existing=collections.find(c=>c.name.toLowerCase()===name.toLowerCase());
            if(existing)return add(existing);
            const c={name,entries:[]};
            collections.push(c);add(c);
        }},
        ...collections.map(c=>({l:c.name,i:'folder',f:()=>add(c)}))
    ];
}
function showCollections(c){
    const list=c?c.entries:collections;
    const empty=c?'This collection is empty.':'Select files or folders, then right-click and choose Add to collection.';
    const rows=list.map((item,i)=>`<div class=tool-row data-index=${i}>
        <button class=entry data-action=open>${c?fic({dir:item.dir,name:base(item.p)}):ic('folder')}
            <span>${esc(c?base(item.p):item.name)}
            <small>${c?esc(parent(item.p)):item.entries.length+' items'}</small></span>
        </button>
        ${c?`<button class=ib title="Show location" data-action=show>${ic('open')}</button>`:''}
        <button class=ib title="Remove reference" data-action=remove>${ic('x')}</button></div>`);
    panel(c?c.name:'Collections',rows.join('')||`<p>${empty}</p>`,c?'<button id=backCollections>All collections</button>':'');
    if(c)$('#backCollections').onclick=()=>showCollections();
    $('#tool .tool-content').onclick=async e=>{
        const button=e.target.closest('[data-action]');if(!button)return;
        const i=+button.closest('[data-index]').dataset.index,item=list[i],action=button.dataset.action;
        tool.close();
        if(action==='remove'){
            if(c||await ask(`Remove “${item.name}” from Collections? The files stay where they are.`,null,true)){
                list.splice(i,1);saveCollections();
            }
            return showCollections(c);
        }
        if(!c)return showCollections(item);
        if(action==='show')return reveal(item.p);
        if(item.dir)return go(A,item.p);
        return launchFile(item.p);
    };
}

const commands=[
    ['clipcut','Cut',ops.clipcut],['clipcopy','Copy',ops.clipcopy],['paste','Paste',ops.paste],
    ['ren','Rename',ops.ren],['del','Recycle',ops.del],['select','Select by pattern',ops.pat],
    ['invert','Invert selection',ops.inv],['flat','Flat view',ops.flat],['sizes','Calculate folder sizes',ops.dsz],
    ['duplicates','Find duplicates',duplicateScan],['terminal','Open terminal',ops.term],
    ['split','Dual panes',toggleDual],['bp','Preview',()=>togglePreview(false)],['tree','Reveal in tree',revealTree],
    ['collections','Collections',()=>showCollections()],['tabs','Save tab group',saveGroup],
    ['bg','Settings',sOpen],['graph','Graph view',gOpen]
];
const buttonFor=id=>$('#actions [data-a="'+id+'"],#top [data-a="'+id+'"],#top #'+id);
let hiddenButtons=new Set(pathsFor('hiddenButtons')),shortcuts=new Map(readList('shortcuts').filter(a=>Array.isArray(a)&&typeof a[1]==='string'));
function applyCommands(){
    for(const [id] of commands){
        const button=buttonFor(id);
        if(button)button.hidden=hiddenButtons.has(id);
    }
    storeList('hiddenButtons',[...hiddenButtons]);storeList('shortcuts',[...shortcuts]);
}
function resetCommands(){
    shortcuts.clear();hiddenButtons.clear();applyCommands();
}
applyCommands();
function keyName(e){
    if(e.ctrlKey&&!e.altKey&&e.shiftKey&&/^Key[A-Z]$/.test(e.code)&&!/^Key[BCDENRTZ]$/.test(e.code))
        return 'Ctrl+Shift+'+e.code.slice(-1);
    if(!e.altKey&&!e.ctrlKey&&!e.shiftKey&&['F1','F8','F9','F10','F12'].includes(e.key))return e.key;
    return '';
}
function runShortcut(e){
    const key=keyName(e);
    if(!key)return false;
    const cmd=commands.find(([id])=>shortcuts.get(id)===key);
    if(!cmd)return false;
    if(cur(A).p==='::pc'&&!['split','bp','tree','collections','tabs','bg','graph'].includes(cmd[0]))toast('Open a folder first');
    else cmd[2]();
    return true;
}
function customize(){
    const working=new Map(shortcuts);
    panel('Toolbar and shortcuts',`<p>Check the buttons to show on the toolbar. Select a shortcut field and press Ctrl+Shift with an unused letter, or F1, F8, F9, F10 or F12. Backspace clears it.</p>
        <p id=feedback role=status></p>`+commands.map(([id,label])=>`<div class=tool-row><label>
        ${buttonFor(id)&&id!=='bg'?`<input type=checkbox data-visible="${id}" ${hiddenButtons.has(id)?'':'checked'}>`:''}${label}</label>
        <input readonly data-shortcut="${id}" aria-label="${label} shortcut" placeholder="Unassigned" value="${esc(working.get(id)||'')}"></div>`).join(''),
        '<button class=pri id=saveCommands>Apply</button><button data-close>Cancel</button><button id=resetCommands>Reset</button>');
    $('#tool .tool-content').onkeydown=e=>{
        const id=e.target.dataset.shortcut;
        if(!id||['Tab','Escape','Control','Shift'].includes(e.key))return;
        e.preventDefault();
        const key=keyName(e),clear=e.key==='Backspace'||e.key==='Delete';
        const taken=commands.find(([k])=>k!==id&&key&&working.get(k)===key);
        const message=clear?'':!key?'Choose a supported, unused shortcut.':taken?'Already assigned to '+taken[1]:'';
        $('#feedback').textContent=message;
        if(message)return;
        e.target.value=key;
        if(clear)working.delete(id);else working.set(id,key);
    };
    $('#saveCommands').onclick=()=>{
        hiddenButtons=new Set([...tool.querySelectorAll('[data-visible]:not(:checked)')].map(x=>x.dataset.visible));
        shortcuts=working;applyCommands();tool.close();
    };
    $('#resetCommands').onclick=()=>{resetCommands();tool.close()};
}

async function copyText(value){
    const result=await fsx.clip(value);
    if(!result.ok)return toast(result.e);
    if(CB?.cut){CB=null;cutShow()}
}
const waiting=[];
let transferring=0;
function transfer(op,items,d){
    if(!S.queue||!transferring)return startTransfer(op,items,d);
    return new Promise(resolve=>{
        const el=document.createElement('div');
        el.className='job';
        el.innerHTML=`<b>Queued ${op} · ${items.length} items</b><small>${esc(d)}</small><button class=sbtn>Cancel</button>`;
        const job={op,items,d,resolve,el};
        waiting.push(job);$('#jobs').appendChild(el);
        el.querySelector('button').onclick=()=>{
            const i=waiting.indexOf(job);
            if(i<0)return;
            waiting.splice(i,1);el.remove();resolve(false);
        };
    });
}
async function startTransfer(op,items,d){
    transferring++;
    try{return await executeTransfer(op,items,d)}
    finally{
        transferring--;
        if(!transferring&&waiting.length){
            const job=waiting.shift();
            job.el.remove();
            startTransfer(job.op,job.items,job.d).then(job.resolve,()=>job.resolve(false));
        }
    }
}
