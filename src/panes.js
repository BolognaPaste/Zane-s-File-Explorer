// Both displays live inside one window. The active pane is the transfer source.
let linkRoots=null;
Object.assign(IC,{
    sendCopy:'<rect x="3" y="6" width="12" height="14" rx="2"/><path d="M7 6V4a1 1 0 0 1 1-1h10a1 1 0 0 1 1 1v3M9 13h13m-3-3 3 3-3 3"/>',
    sendMove:'<path d="M11 5H4v14h7M9 12h12m-5-5 5 5-5 5"/>',
    compare:'<path d="M12 3v18M8 6H4a1 1 0 0 0-1 1v10a1 1 0 0 0 1 1h4M16 6h4a1 1 0 0 1 1 1v10a1 1 0 0 1-1 1h-4M6 12h2m8 0h2"/>'
});
const railActions=[
    ['copy','sendCopy','Copy Files',ops.copy],
    ['move','sendMove','Move',ops.move],




];
const rail=$('#rail');
rail.innerHTML=railActions.map(([id,icon,label])=>`<button class=opbtn data-rail="${id}" title="${label}" aria-label="${label}" disabled>${ic(icon)}<span>${label}</span></button>`).join('');
rail.onmousedown=e=>e.preventDefault();
rail.onclick=e=>{
    const b=e.target.closest('[data-rail]');
    if(!b||b.disabled)return;
    $('#qs').blur();
    railActions.find(([id])=>id===b.dataset.rail)[3]();
};
function railState(){
    const source=cur(A),dest=cur(1-A);
    if(!source?.p||!dest?.p)return;
    const folders=source.p!=='::pc'&&dest.p!=='::pc';
    if(linkRoots&&(!S.dual||!folders||source.locked||dest.locked||linkRoots.some((root,i)=>cur(i)!==root.tab)))linkRoots=null;
    rail.classList.toggle('reverse',A===1);
    rail.hidden=!S.dual;






    for(const b of rail.querySelectorAll('button')){
        const id=b.dataset.rail;
        if(id==='copy'||id==='move'){
            const hint=S.windowsKeys?'':id==='copy'?' (F5)':' (F6)';
            b.title=(id==='copy'?'Copy':'Move')+' selection to '+(dest.p==='::pc'?'other pane':dest.p)+hint;
            b.disabled=!folders||!source.sel.size;
        }





    }
}
function unlinkPanes(){
    linkRoots=null;
    railState();
}
function toggleLink(){
    if(linkRoots)return unlinkPanes();
    linkRoots=[0,1].map(i=>({tab:cur(i),p:cur(i).p}));
    railState();
    toast('Navigation linked for matching subfolders',1);
}
async function go(i,p,push=true,want){
    const old=cur(i),path=old.p,roots=linkRoots;
    const ok=await loadFolder(i,p,push,want);
    railState();
    if(!ok||!roots||roots!==linkRoots||path===p||old!==cur(i))return ok;
    const root=nk(roots[i].p);
    if(nk(p)!==root&&!nk(p).startsWith(root+sepOf(p))){
        unlinkPanes();toast('Outside the linked folders. Navigation unlinked.',1);return ok;
    }
    const suffix=p.slice(root.length).replace(/^[\\/]+/,'');
    const other=roots[1-i].p,target=suffix?join(other,suffix):other;
    if(nk(cur(1-i).p)!==nk(target)&&!await loadFolder(1-i,target)){
        unlinkPanes();toast('Matching folder unavailable. Navigation unlinked.');
    }
    railState();
    return ok;
}
