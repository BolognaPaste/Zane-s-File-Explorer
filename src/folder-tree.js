// The disclosure tree is for navigation. Its entries never become file rows,
// so opening a branch cannot change a selection or the targets of a transfer.
function folderArrow(p,expanded=false){
    const label=(expanded?'Collapse ':'Expand ')+base(p);
    return `<button tabindex="-1" class="subfolders" data-branch="${esc(p)}" aria-expanded="${expanded}" title="${esc(label)}" aria-label="${esc(label)}">${ic('chev')}</button>`;
}
function branchHtml(node){
    const content=node.error?`<div class=branch-note>${esc(node.error)}</div>`:
        !node.names?'<div class=branch-note>Loading…</div>':
        !node.names.length?'<div class=branch-note>No subfolders</div>':
        node.names.map(name=>{
            const p=join(node.path,name),child=node.children.get(nk(p));
            return `<div class="si branch-item" data-p="${esc(p)}" title="${esc(p)}">
                ${folderArrow(p,!!child)}${ic('folder','fi k-dir')}<span class=sl>${esc(name)}</span>
            </div>${child?branchHtml(child):''}`;
        }).join('');
    return `<div class="branch" role="group" aria-label="${esc(node.path)}">${content}</div>`;
}
function branchBelow(t,p){
    const node=t.branches?.get(nk(p));
    return node?branchHtml(node):'';
}
function renderBranch(i,t,key){
    if(cur(i)!==t)return;
    const root=t.branches.get(key);
    const button=[...$('#p'+i).querySelectorAll('.row .subfolders')].find(b=>nk(b.dataset.branch)===key);
    if(!button)return;
    const row=button.closest('.row'),next=row.nextElementSibling;
    if(next?.classList.contains('branch'))next.remove();
    button.outerHTML=folderArrow(button.dataset.branch,!!root);
    if(root)row.insertAdjacentHTML('afterend',branchHtml(root));
}
async function readBranch(i,t,key,node){
    const version=node.version=(node.version||0)+1;
    const result=await fsx.list(node.path);
    if(node.version!==version)return;
    if(result.ok){
        node.error=null;
        node.names=result.v.filter(r=>r.dir&&(S.hidden||!r.hidden)).map(r=>r.name).sort(NCB.compare);
        if(node.children.size){
            const live=new Set(node.names.map(name=>nk(join(node.path,name))));
            for(const [path,child] of node.children){
                if(!live.has(path))node.children.delete(path);
                else readBranch(i,t,key,child);
            }
        }
    }else node.error=result.e;
    if(t.branches?.has(key))renderBranch(i,t,key);
}
function refreshBranches(i,t){
    if(!t.branches?.size)return;
    const roots=new Set(t.all.filter(r=>r.dir).map(r=>nk(rp(t,r))));
    for(const [key,node] of t.branches){
        if(!roots.has(key))t.branches.delete(key);
        else readBranch(i,t,key,node);
    }
}
function toggleBranch(i,button,expand){
    const t=cur(i),p=button.dataset.branch;
    t.branches??=new Map();
    let container=t.branches,branch=button.closest('.branch');
    const ancestors=[];
    while(branch){
        const owner=branch.previousElementSibling.querySelector('.subfolders');
        ancestors.unshift(nk(owner.dataset.branch));
        branch=branch.parentElement.closest('.branch');
    }
    const key=ancestors[0]||nk(p);
    for(const ancestor of ancestors)container=container.get(ancestor).children;
    if(container.has(nk(p))){
        if(expand===true)return;
        container.delete(nk(p));
    }else{
        if(expand===false)return;
        const node={path:p,children:new Map()};
        container.set(nk(p),node);
        readBranch(i,t,key,node);
    }
    renderBranch(i,t,key);
}
function treeArrowKey(t,key){
    if(t.v||!['ArrowRight','ArrowLeft'].includes(key))return false;
    const button=rowAt(A,t.f)?.querySelector('.subfolders');
    if(!button)return false;
    toggleBranch(A,button,key==='ArrowRight');
    return true;
}
