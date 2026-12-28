// Run from the repository root with Node and an installed Chrome or Edge.
const fs=require('node:fs'),path=require('node:path'),{spawnSync}=require('node:child_process');
const {pathToFileURL}=require('node:url');
const browser=process.env.CHROME||['C:/Program Files/Google/Chrome/Application/chrome.exe','C:/Program Files (x86)/Microsoft/Edge/Application/msedge.exe'].find(fs.existsSync);
const dir=path.resolve('src-tauri/target/ui-checks');
fs.mkdirSync(dir,{recursive:true});
const html=fs.readFileSync('src/index.html','utf8');
function fixture(){
    window.errors=[];
    addEventListener('error',e=>errors.push(e.message+' '+e.lineno));
    addEventListener('unhandledrejection',e=>errors.push(e.reason?.stack||String(e.reason)));
    localStorage.clear();
    const places=['Desktop','Documents','Downloads','Pictures','Music','Videos','Home'].map(n=>[n,'C:\\Users\\Example\\'+n]);
    const drives=[{p:'C:\\',name:'Local Disk',total:512*2**30,free:172*2**30},{p:'D:\\',name:'Projects',total:1024*2**30,free:820*2**30}];
    const sample=['Assets','Design','Invoices','Notes','Archive.zip','Budget.xlsx','Meeting notes.md','Mountain.jpg','Presentation.pdf','Readme.txt','Roadmap.docx','Styles.css','Video.mp4'];
    window.rows=sample.map((name,i)=>({name,dir:i<4,mtime:Date.now()-i*86400000,ctime:1690000000000,size:i<4?0:14794*i}));
    let clip=null;
    const albums=['Sea Glass','Summer Roads','Nocturne','Breakwater','After Hours','Reflections','Signals','Flight','Citrus Grove','Starlight','Undertow','Northern Sky'];
    function art(p){
        const name=p.split('\\').at(-1),i=Math.max(0,albums.indexOf(name));
        const code=name.endsWith('.mp4')?118:name.endsWith('.jpg')?105:97;
        const canvas=document.createElement('canvas');
        canvas.width=code===118?320:180;canvas.height=180;
        const ctx=canvas.getContext('2d');
        const hue=(i*91+176)%360;
        const bg=ctx.createLinearGradient(0,0,140,180);
        bg.addColorStop(0,'hsl('+hue+',38%,18%)');bg.addColorStop(1,'hsl('+(hue+32)+',45%,68%)');
        ctx.fillStyle=bg;ctx.fillRect(0,0,320,180);
        ctx.fillStyle='#ffe9af';ctx.beginPath();ctx.arc(60+i*7,75,26+i%4*7,0,7);ctx.fill();
        for(let j=0;j<4;j++){
            ctx.fillStyle='hsl('+(hue+j*8)+',44%,'+(42-j*8)+'%)';
            ctx.beginPath();ctx.moveTo(0,180);
            for(let x=0;x<=320;x+=5)ctx.lineTo(x,100+16*j+Math.sin(x/(18+i)+j+i)*14);
            ctx.lineTo(320,180);ctx.fill();
        }
        ctx.fillStyle='#fff';ctx.font='bold 13px sans-serif';ctx.fillText(name.toUpperCase(),12,21);
        const raw=atob(canvas.toDataURL().split(',')[1]);
        return Uint8Array.from([code,...Array.from(raw,c=>c.charCodeAt(0))]).buffer;
    }
    window.__TAURI__={core:{convertFileSrc:()=>'',invoke:async(cmd,o)=>{
        switch(cmd){
            case 'thumbnail':return o.p.endsWith('No cover.ogg')?new Uint8Array([97]).buffer:art(o.p);
            case 'media_folders':return o.dirs[0].includes('Albums');
            case 'pcinfo':return {places,drives};
            case 'list':return o.dir.endsWith('Albums')?albums.map((name,i)=>({...rows[i],name,dir:true})):
                o.dir.endsWith('Media')?['Coast.jpg','Sunrise.mp4','Track.flac','Field.mp3','No cover.ogg'].map((name,i)=>({...rows[i+5],name})):
                o.dir==='D:\\'?[]:o.dir.endsWith('Downloads')?
                ['April receipts.zip','Camera import','Expense report.xlsx','IMG_0122.jpg','IMG_0123.jpg','IMG_0124.jpg','Project brief.pdf'].map((name,i)=>({...rows[i+5],dir:i===1,name})):rows;
            case 'read_text':return 'Example text';
            case 'files_clip':clip={p:o.items,cut:o.cut};return;
            case 'files_read':return clip;
            case 'search':return {rows:rows.slice(-2),more:false};
            case 'duplicates':return {groups:[[5,['C:\\a','C:\\b']]],skipped:0};
            case 'sendto_list':case 'apps':return [];
            case 'watch':case 'open_path':case 'stop_search':return;
            case 'conflicts':return [];
            case 'copy':return {done:o.items.map(p=>[p,o.dest+'\\'+p.split('\\').at(-1)]),replaced:[],error:null,cancelled:false};
            default:throw Error('Unexpected call '+cmd);
        }
    }}};
}
async function check(mode){
    function assert(value,name){if(!value)throw Error(name)}
    try{
        const key=(key,opts={})=>document.body.dispatchEvent(new KeyboardEvent('keydown',{key,bubbles:true,cancelable:true,...opts}));
        const ctrl={ctrlKey:true};
        assert(S.dual&&!S.stacked&&cur(0).p.endsWith('Home')&&cur(1).p.endsWith('Downloads')&&$('#p0').getBoundingClientRect().right<$('#p1').getBoundingClientRect().left,'boot dual');
        assert($('#top').scrollWidth<=innerWidth,'toolbar overflow');
        assert($('#actions').scrollWidth<=innerWidth,'actions overflow');
        assert(!$('#p0').hidden&&!$('#p1').hidden&&$('#p0 .list')&&$('#p1 .list'),'two live lists');
        assert(!$('#p0 .row.dir .subfolders').hidden,'subfolder shortcut');
        if(mode==='media'){
            S.theme='dark';sApply();
            await go(0,'C:\\Albums');await go(1,'D:\\Media');
            await new Promise(resolve=>setTimeout(resolve,350));
            assert(cur(0).v===160&&cur(1).v===160,'automatic media views');
            assert($('#p0 .grid .dir .media-art[data-kind=aud] img'),'album cover');
            assert($('#p1 .missing-art[data-format=OGG]'),'fallback for unavailable album art');
            for(const k of ['pic','vid','aud'])assert($('#p1 .grid .media-art[data-kind='+k+'] img'),'thumbnail '+k);
            viewSet(1,0);await go(1,'D:\\');await go(1,'D:\\Media');
            assert(!cur(1).v,'explicit details retained');
            viewSet(1,160);
            return;
        }
        if(mode==='dual'){pick(cur(0),5,'o');upd(0);return}await go(0,'::pc');
        assert(document.querySelectorAll('#p0 .pcc').length===8,'home tiles');if(mode==='home')return;
        await go(0,'C:\\Users\\Example\\Documents');
        pick(cur(0),5,'o');upd(0);
        if(mode==='dark'){S.theme='dark';togglePreview(true);return}
        const expand=async selector=>{
            $(selector).click();
            await new Promise(resolve=>setTimeout(resolve,15));
        };
        await expand('#p0 .row.dir .subfolders');
        assert($('#p0 .row.dir + .branch .branch-item')&&!$('#p1 .branch'),'inline tree confined to active pane');
        assert($('#cm').style.display!=='block'&&cur(0).sel.has(5),'no popup or selection change');
        await expand('#p0 .branch-item .subfolders');
        assert($('#p0 .branch .branch .branch-item'),'nested tree');
        if(mode==='tree')return;
        await expand('#p0 .row.dir .subfolders');
        assert(!$('#p0 .branch'),'collapse entire branch');
        viewSet(0,160);
        await expand('#p0 .grid .row.dir .subfolders');
        assert($('#p0 .grid > .branch'),'thumbnail tree');
        await expand('#p0 .branch-item');
        assert(cur(0).p.endsWith('Assets\\Assets')&&!$('#p0 .branch'),'navigate into child');
        await go(0,'C:\\Users\\Example\\Documents');viewSet(0,0);pick(cur(0),5,'o');upd(0);
        await go(1,'D:\\');
        assert($('#p0 .tabs').getBoundingClientRect().top>$('#p0 .list').getBoundingClientRect().top,'tabs at bottom');
        assert($('#p0 .row.sel .tx').textContent==='Budget.xlsx','select file');
        key('c',ctrl);await clipboardWrite;assert(CB.p[0].endsWith('Budget.xlsx'),'clipboard');
        const a=cur(0);a.locked=true;
        await go(0,'C:\\Elsewhere');assert(cur(0)!==a&&a.p.endsWith('Documents'),'locked tab');
        closeTab(0,1);assert(cur(0)===a,'close');
        a.locked=false;toggleLink();await go(0,a.p+'\\Assets');assert(cur(1).p.endsWith('Assets'),'linked navigation');await go(0,parent(a.p));unlinkPanes();
        columnDialog();$('#tool [data-col=ctime]').click();$('#apply').click();
        assert($('#p0 [data-s=ctime]'),'added column');
        assert(parseQ('name:*.txt -draft size:>1MB').exclude[0]==='draft','query');
        assert(filterMatch({name:'test.csv'},'t?*.csv'),'glob');
        await runSearch(0,'*.txt');assert(cur(0).rows.length===2,'search');
        clearSearch(0);await go(0,a.p,false);
        await compareFolders();assert(document.querySelectorAll('[data-sync]:checked').length===9,'compare');
        tool.close();
        await duplicateScan();assert($('#tool [data-path]'),'duplicate groups');tool.close();
        favoriteFile('C:\\Example.txt');library('favorites');assert($('#tool .entry'),'favorites');tool.close();
        key('P',{altKey:true,shiftKey:true});assert(S.prev&&S.details,'details');
        key('p',{altKey:true});assert(S.prev&&!S.details,'preview');
        key('i',ctrl);assert(a.sel.size>0,'invert');
        $('#top [data-m=view]').click();key('ArrowDown');assert($('#cm .highlight'),'menu keyboard');key('Escape');
        assert($('#cm').style.display==='none','dismiss menu');
        key('Tab');assert(A===1,'switch panes');
        key('Tab');assert(A===0,'switch back');
        assert(fileMenu(a).some(x=>x.l==='Add to collection'),'selection menu');
        assert(CMDM.archives(a).length>0,'archive menu');
        assert(!$('#rail [data-rail=copy]').disabled,'copy to destination');
        $('#rail [data-rail=copy]').click();
        assert($('#dlg').open&&$('#dm').textContent.includes('D:'),'transfer confirmation');
        $('#dlg').close('cancel');
        await new Promise(resolve=>setTimeout(resolve,40));
        S.queue=true;
        const first=transfer('copy',['C:\\one'],'D:\\');
        const second=transfer('copy',['C:\\two'],'D:\\');
        assert(waiting.length===1,'queued');
        assert(await first&&await second&&waiting.length===0,'queue drained');
        const malformed=photoFields([255,216,255,225,0,1]);
        assert(!malformed.length,'invalid JPEG');
        const photo=photoFields([255,216,255,225,0,34,69,120,105,102,0,0,73,73,42,0,8,0,0,0,1,0,15,1,2,0,4,0,0,0,65,66,67,0,0,0,0,0]);
        assert(photo[0]?.[1]==='ABC','EXIF camera');
        sOpen();assert($('#sv [data-opt=classic]'),'theme selector');$('#custom').click();assert($('#tool [data-shortcut=split]'),'shortcut bindings');tool.close();sClose();showCollections();assert(tool.open,'collections');tool.close();
        assert(validTabs(['C:\\a',{p:'D:\\b',locked:true},null]).length===2,'legacy session');
    }catch(err){errors.push(err.stack)}
    finally{
        document.title=errors.length?'FAIL '+errors.join(' | '):'PASS';
    }
}
for(const mode of process.argv.slice(2).length?process.argv.slice(2):['home','dark','dual','test','media','tree']){
    const entry=path.join(dir,mode+'.html');
    const source=html.replace('<meta charset=utf-8>',()=>`<meta charset=utf-8><base href="${pathToFileURL(path.resolve('src')+path.sep)}"><script>(${fixture})();</script>`);
    fs.writeFileSync(entry,source+`<script>setTimeout(()=>(${check})('${mode}'),100)</script>`);
    const result=spawnSync(browser,['--headless','--disable-gpu','--disable-background-networking','--no-first-run','--no-default-browser-check','--user-data-dir='+path.join(dir,'profile'),`--window-size=${mode==='test'?740:mode==='dual'?1014:1360},820`,'--virtual-time-budget=1200','--dump-dom','--screenshot='+path.join(dir,mode+'.png'),pathToFileURL(entry).href],{encoding:'utf8',timeout:25000,windowsHide:true,maxBuffer:8e6});
    const title=result.stdout?.match(/<title>([\s\S]*?)<\/title>/)?.[1];
    console.log(mode,title||result.error||[result.status,result.signal,result.stderr?.slice(-700),result.stdout?.slice(0,100)]);
    if(title!=='PASS')process.exitCode=1;
}
