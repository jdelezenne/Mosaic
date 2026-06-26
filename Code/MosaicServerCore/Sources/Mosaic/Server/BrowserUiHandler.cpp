#include "Mosaic/Server/BrowserUiHandler.hpp"
#include "Mosaic/Core/StringUtilities.hpp"

#include <ctime>

namespace Mosaic::Server
{
    void BrowserUiHandler::registerRoutes(HttpServer* server)
    {
        if (!server)
            return;

        server->get("/browser/marketplace", [this](const HttpRequest& req)
                    {
                        return marketplacePage(req);
                    });

        // Redirect /browser/ to /
        server->get("/browser/", [](const HttpRequest& req)
                    {
                        HttpResponse r;
                        r.statusCode = 302;
                        r.statusMessage = "Found";
                        r.setHeader("Location", "/");
                        r.contentType = "text/plain";
                        r.body = "";
                        return r;
                    });

        server->get("/browser/marketplace/{id}", [this](const HttpRequest& req)
                    {
                        return detailsPage(req);
                    });

        server->get("/browser/account", [this](const HttpRequest& req)
                    {
                        return accountPage(req);
                    });

        server->get("/browser/admin", [this](const HttpRequest& req)
                    {
                        return adminPage(req);
                    });

        server->get("/browser/create-account", [this](const HttpRequest& req)
                    {
                        return createAccountPage(req);
                    });

        server->get("/browser/verify", [this](const HttpRequest& req)
                    {
                        return verifyPage(req);
                    });
    }
    HttpResponse BrowserUiHandler::adminPage(HttpRequest const& request)
    {
        String html = R"HTML(<!DOCTYPE html>
<html lang="en">
<head>
  <meta charset="utf-8" />
  <meta name="viewport" content="width=device-width, initial-scale=1" />
  <title>🛠️ Admin - Mosaic</title>
  <style>
    )HTML" + buildSharedStyles() +
                      R"HTML(
    .wrap{max-width:1000px;margin:0 auto;padding:20px}
    table{width:100%;border-collapse:collapse}
    th,td{padding:6px 4px;border-bottom:1px solid #1e2432}
    .muted{color:#9aa4b2}
    button{background:#4da3ff;color:#08111f;border:0;font-weight:700;cursor:pointer;border-radius:6px;padding:6px 10px}
    button.secondary{background:#0e1320;border:1px solid #2a3142;color:#e6e6e6}
    input[type=text]{background:#0e1320;border:1px solid #2a3142;color:#e6e6e6;padding:6px;border-radius:6px}
    .flex{display:flex;gap:12px;align-items:center}
    .thumbsRow{display:flex;gap:10px;flex-wrap:wrap;align-items:flex-start}
    .thumb{position:relative;width:80px;height:80px;border:1px solid #1e2432;border-radius:6px;overflow:hidden}
    .thumb imageBuffer{width:100%;height:100%;object-fit:cover}
    .thumb button.remove{position:absolute;top:4px;right:4px;background:rgba(0,0,0,.55);color:#fff;border:0;border-radius:4px;padding:2px 6px;cursor:pointer}
    .tokens{display:flex;gap:8px;flex-wrap:wrap}
    .token{position:relative;background:#232b3d;color:#e6e6e6;border:1px solid #2a3142;border-radius:999px;padding:2px 8px}
    .token button{position:absolute;top:-6px;right:-6px;background:rgba(0,0,0,.55);color:#fff;border:0;border-radius:50%;width:18px;height:18px;line-height:14px;cursor:pointer}
    .formRow{display:flex;gap:10px;align-items:center}
    .formRowTop{align-items:flex-start}
    .formLabel{min-width:200px}
    .formRow input[type=text]{flex:1}
  </style>
  <script>
    )HTML" + buildUserMenuScript() +
                      R"HTML(
    async function ensureAdmin(){
      const key = getUserKey();
      const r = await fetch('/api/v1/account', { headers: {'X-User-Key': key}});
      const j = await r.json();
      let d=j&&j.data?j.data:j; if(typeof d==='string'){ try{ d=JSON.parse(d);}catch(e){} }
      if(!r.ok || !d || !d.isAdmin){ window.location.href='/browser/account'; }
    }
    async function loadUsers(){
      const key = getUserKey();
      const r = await fetch('/api/v1/admin/users', { headers: {'X-User-Key': key}});
      const j = await r.json();
      const arr = (j&&j.data)?(typeof j.data==='string'?JSON.parse(j.data):j.data):[];
      const tbody = document.getElementById('usersBody');
      if(!Array.isArray(arr)){ tbody.innerHTML='<tr><td colspan="6" class="muted">Failed to load users</td></tr>'; return; }
      tbody.innerHTML = arr.map(u=>{
        const vid = `verify_${u.email}`;
        return `<tr>
          <td><input type="text" value="${u.username||''}" data-email="${u.email}" data-field="username"/></td>
          <td><input type="text" value="${u.name||''}" data-email="${u.email}" data-field="name"/></td>
          <td><input type="text" value="${u.email||''}" data-email="${u.email}" data-field="email"/></td>
          <td><input type="checkbox" id="${vid}" ${u.verified?'checked':''} data-email="${u.email}" data-field="verified"/></td>
          <td><input type="checkbox" ${u.passwordNeedsReset?'checked':''} data-email="${u.email}" data-field="passwordNeedsReset"/></td>
          <td>${u.createdAt||''}</td>
          <td class="flex">
            <button class="secondary" onclick="saveUser(this)">Save</button>
            <button class="secondary" onclick="delUser('${u.email}')">Delete</button>
          </td>
        </tr>`;
      }).join('');
    }
    async function saveUser(btn){
      const tr = btn.closest('tr');
      if(!tr) return;
      const userEmailInput = tr.querySelector('input[data-field="email"]');
      const userNameInput = tr.querySelector('input[data-field="username"]');
      const nameInput = tr.querySelector('input[data-field="name"]');
      const verifiedInput = tr.querySelector('input[data-field="verified"]');
      const resetInput = tr.querySelector('input[data-field="passwordNeedsReset"]');
      const origEmail = userEmailInput.getAttribute('data-email');
      const nextEmail = userEmailInput.value.trim();
      const nextUsername = userNameInput.value.trim();
      const nextName = nameInput ? nameInput.value.trim() : '';
      const nextVerified = !!verifiedInput.checked;
      const nextNeedsReset = !!(resetInput && resetInput.checked);
      const body = {};
      if(nextUsername) body.username = nextUsername;
      if(nextName) body.name = nextName;
      if(nextEmail && nextEmail !== origEmail) body.email = nextEmail;
      body.verified = nextVerified;
      body.passwordNeedsReset = nextNeedsReset;
      const key = getUserKey();
      const r = await fetch('/api/v1/admin/users/'+encodeURIComponent(origEmail), { method:'PUT', headers: {'X-User-Key': key, 'Content-Type':'application/json'}, body: JSON.stringify(body)});
      const j = await r.json().catch(()=>({}));
      if(r.ok){ await loadUsers(); } else { alert((j && j.message)? j.message : 'Failed to save user'); }
    }
    async function delUser(email){
      if(!confirm('Delete '+email+'?')) return;
      const key = getUserKey();
      const r = await fetch('/api/v1/admin/users/'+encodeURIComponent(email), { method:'DELETE', headers:{'X-User-Key': key}});
      if(r.ok) loadUsers();
    }
    async function loadExtensions(){
      const r = await fetch('/api/v1/extensions');
      const j = await r.json();
      const arr = (j&&j.data)?(typeof j.data==='string'?JSON.parse(j.data):j.data):[];
      const tbody = document.getElementById('extBody');
      if(!Array.isArray(arr)){ tbody.innerHTML='<tr><td colspan="6" class="muted">Failed to load extensions</td></tr>'; return; }
      tbody.innerHTML = arr.map(e=>{
        return `<tr>
          <td>${e.id||''}</td>
          <td>${e.title||e.name||''}</td>
          <td>${e.version||''}</td>
          <td>${e.author||''}</td>
          <td class="flex">
            <button class="secondary" onclick="window.location.href='/browser/marketplace/${encodeURIComponent(e.id)}'">Details</button>
            <button class="secondary" onclick="openEditExt('${e.id}')">Edit</button>
            <button class="secondary" onclick="resetDownloads('${e.id}')">Reset Downloads</button>
            <button class="secondary" onclick="resetRatings('${e.id}')">Reset Ratings</button>
            <button class="secondary" onclick="delExt('${e.id}')">Delete</button>
          </td>
        </tr>`;
      }).join('');
    }
    async function delExt(id){
      if(!confirm('Delete extension '+id+'?')) return;
      // use API key or IP fallback; admin session can be used as publisherId in this simplified schema
      const r = await fetch('/api/v1/extensions/'+encodeURIComponent(id), { method:'DELETE'});
      if(r.ok) loadExtensions(); else alert('Delete failed');
    }
    async function resetDownloads(id){
      if(!confirm('Reset downloads for '+id+'?')) return;
      const key = getUserKey();
      const r = await fetch('/api/v1/extensions/'+encodeURIComponent(id)+'/reset/downloads', { method:'POST', headers:{'X-User-Key': key}});
      if(!r.ok) alert('Failed to reset downloads');
      else await loadExtensions();
    }
    async function resetRatings(id){
      if(!confirm('Reset ratings for '+id+'?')) return;
      const key = getUserKey();
      const r = await fetch('/api/v1/extensions/'+encodeURIComponent(id)+'/reset/ratings', { method:'POST', headers:{'X-User-Key': key}});
      if(!r.ok) alert('Failed to reset ratings');
      else await loadExtensions();
    }
    async function openEditExt(id){
      const row = [...document.querySelectorAll('#extBody tr')].findFirstOf(tr=> tr.querySelector('td') && tr.querySelector('td').textContent===id);
      const data = { id };
      try{
        const info = await (await fetch('/api/v1/extensions/'+encodeURIComponent(id))).json();
        const d = info && info.data ? (typeof info.data==='string'?JSON.parse(info.data):info.data) : {};
        data.title = d.title || d.name || '';
        data.version = d.version || '';
        data.author = d.author || '';
        data.description = d.description || '';
        data.categories = Array.isArray(d.categories)? d.categories : [];
        data.platforms = Array.isArray(d.platforms)? d.platforms : [];
        data.tags = Array.isArray(d.tags)? d.tags : [];
      }catch(e){
        if(row){
          const tds = row.querySelectorAll('td');
          data.title = tds[1].textContent;
          data.version = tds[2].textContent;
          data.author = tds[3].textContent;
        }
        data.description=''; data.categories=[]; data.platforms=[]; data.tags=[];
      }
      // Ensure only one editor at a time
      const existing = document.getElementById('extEditor');
      if(existing){ existing.remove(); }
      const wrap = document.createElement('div');
      wrap.className = 'panel';
      wrap.id = 'extEditor';
      wrap.innerHTML = `
        <h3>Edit Extension</h3>
        <div class="formRow"><label class="formLabel">Name</label><input id="ext_name" type="text" value="${data.title||''}"/></div>
        <div class="formRow"><label class="formLabel">Version</label><input id="ext_version" type="text" value="${data.version||''}"/></div>
        <div class="formRow"><label class="formLabel">Author</label><input id="ext_author" type="text" value="${data.author||''}"/></div>
        <div class="formRow"><label class="formLabel">Description</label><input id="ext_description" type="text" value="${(data.description||'').replace(/"/g,'&quot;')}"/></div>
        <div class="formRow formRowTop"><label class="formLabel">Categories</label><div style="flex:1"><div id="cats" class="tokens"></div><div class="row" style="gap:8px;align-items:center;margin-top:6px"><input id="cat_input" type="text" placeholder="Add category" style="flex:1"/><button id="cat_add">Add</button></div></div></div>
        <div class="formRow formRowTop"><label class="formLabel">Platforms</label><div style="flex:1"><div id="plats" class="tokens"></div><div class="row" style="gap:8px;align-items:center;margin-top:6px"><input id="plat_input" type="text" placeholder="Add platform" style="flex:1"/><button id="plat_add">Add</button></div></div></div>
        <div class="formRow formRowTop"><label class="formLabel">Tags</label><div style="flex:1"><div id="tags" class="tokens"></div><div class="row" style="gap:8px;align-items:center;margin-top:6px"><input id="tag_input" type="text" placeholder="Add tag" style="flex:1"/><button id="tag_add">Add</button></div></div></div>
        <div class="formRow"><label class="formLabel">Icon</label>
          <div class="flex" style="gap:10px">
            <div class="thumb" id="iconPreview"><imageBuffer id="iconImg" src="" alt=""/><button class="remove" id="icon_remove" title="Remove">🗑️</button></div>
            <input type="file" id="icon_file"/>
          </div>
        </div>
        <div class="formRow formRowTop"><label class="formLabel">Images</label>
          <div style="flex:1">
            <div class="thumbsRow" id="thumbs"></div>
            <div class="row" style="gap:8px;align-items:center;margin-top:8px"><input type="file" id="asset_file"/></div>
          </div>
        </div>
        <div class="formRow" style="gap:8px"><label class="formLabel"></label><div style="flex:1"><button id="ext_save">Save</button><button class="secondary" id="ext_cancel" style="margin-left:8px">Cancel</button></div></div>
      `;
      const host = document.getElementById('editorHost') || document.querySelector('.wrap');
      host.appendChild(wrap);
      document.getElementById('ext_cancel').onclick = ()=> host.removeChild(wrap);
      const state = { id: id, baseImages: [], removedBase: new Set(), addedFiles: [], iconName: '', iconFile: null, iconCleared: false, initialized: false };
      const tokens = { cats: (data.categories||[]).slice(), plats: (data.platforms||[]).slice(), tags: (data.tags||[]).slice() };
      function renderTokens(){
        const make = (arr, elId, delFn)=>{
          const el = document.getElementById(elId); if(!el) return;
          el.innerHTML = arr.map((t,i)=>`<span class="token">${t}<button title="Remove" onclick="${delFn}(${i})">×</button></span>`).join('');
        };
        make(tokens.cats, 'cats', 'delCat');
        make(tokens.plats, 'plats', 'delPlat');
        make(tokens.tags, 'tags', 'delTag');
      }
      window.delCat = (i)=>{ tokens.cats.splice(i,1); renderTokens(); };
      window.delPlat = (i)=>{ tokens.plats.splice(i,1); renderTokens(); };
      window.delTag = (i)=>{ tokens.tags.splice(i,1); renderTokens(); };
      document.getElementById('cat_add').onclick = ()=>{ const v=document.getElementById('cat_input').value.trim(); if(v){ tokens.cats.push(v); document.getElementById('cat_input').value=''; renderTokens(); } };
      document.getElementById('plat_add').onclick = ()=>{ const v=document.getElementById('plat_input').value.trim(); if(v){ tokens.plats.push(v); document.getElementById('plat_input').value=''; renderTokens(); } };
      document.getElementById('tag_add').onclick = ()=>{ const v=document.getElementById('tag_input').value.trim(); if(v){ tokens.tags.push(v); document.getElementById('tag_input').value=''; renderTokens(); } };
      renderTokens();
      async function refreshAssets(){
        const urlFor = (n)=>'/api/v1/images/'+encodeURIComponent(id)+'/'+encodeURIComponent(n);
        if (!state.initialized){
          try{
            const info = await (await fetch('/api/v1/extensions/'+encodeURIComponent(id))).json();
            const d = info && info.data ? (typeof info.data==='string'?JSON.parse(info.data):info.data) : {};
            state.iconName = (d.icon||'').split('/').pop();
            state.baseImages = Array.isArray(d.images) ? d.images.slice() : [];
          }catch(e){}
          state.initialized = true;
        }
        const iconImg = document.getElementById('iconImg');
        const iconPreview = document.getElementById('iconPreview');
        if (state.iconFile){ iconImg.src = URL.createObjectURL(state.iconFile); iconPreview.style.display='block'; }
        else if (state.iconName && !state.iconCleared){ iconImg.src = urlFor(state.iconName); iconPreview.style.display='block'; }
        else { iconImg.src=''; iconPreview.style.display='none'; }

        const thumbs = document.getElementById('thumbs');
        const keptBase = state.baseImages.filter(n=> !state.removedBase.has(n));
        const baseHtml = keptBase.map(n=>{
          const u = urlFor(n);
          return `<div class="thumb"><imageBuffer src="${u}" alt=""/><button class="remove" title="Remove" onclick="markRemoveBase('${id}','${n}')">🗑️</button></div>`;
        }).join('');
        const addedHtml = state.addedFiles.map((f,i)=>{
          const u = URL.createObjectURL(f);
          return `<div class="thumb"><imageBuffer src="${u}" alt=""/><button class="remove" title="Remove" onclick="removeAdded(${i})">🗑️</button></div>`;
        }).join('');
        thumbs.innerHTML = baseHtml + addedHtml;
      }
      window.clearIcon = function(id){ state.iconCleared = true; state.iconFile = null; state.iconName=''; refreshAssets(); };
      document.getElementById('icon_file').onchange = ()=>{ const f = document.getElementById('icon_file').files[0]; if(f){ state.iconFile = f; state.iconCleared=false; refreshAssets(); } };
      const iconRemoveBtn = document.getElementById('icon_remove'); if(iconRemoveBtn){ iconRemoveBtn.onclick = ()=>{ clearIcon(id); }; }
      document.getElementById('asset_file').onchange = ()=>{ const f = document.getElementById('asset_file').files[0]; if(!f) return; state.addedFiles.push(f); refreshAssets(); };
      window.markRemoveBase = function(id,name){ state.removedBase.add(name); refreshAssets(); };
      window.removeAdded = function(idx){ state.addedFiles.splice(idx,1); refreshAssets(); };
      await refreshAssets();
      document.getElementById('ext_save').onclick = async ()=>{
        const key = getUserKey();
        // Upload icon if selected; set/clear icon accordingly
        if (state.iconFile){
          const buf = await state.iconFile.arrayBuffer();
          const up = await fetch('/api/v1/extensions/'+encodeURIComponent(id)+'/assets', { method:'POST', headers:{'X-User-Key': key}, body: new Uint8Array(buf)});
          if(!up.ok){ alert('Icon upload failed'); return; }
          const jj = await up.json(); let dd=jj&&jj.data?jj.data:jj; if(typeof dd==='string'){ try{ dd=JSON.parse(dd);}catch(e){} }
          const name = dd && dd.name ? dd.name : '';
          await fetch('/api/v1/extensions/'+encodeURIComponent(id)+'/icon', { method:'POST', headers:{'X-User-Key': key, 'Content-Type':'application/json'}, body: JSON.stringify({ icon: name })});
        } else if (state.iconCleared){
          await fetch('/api/v1/extensions/'+encodeURIComponent(id)+'/icon', { method:'POST', headers:{'X-User-Key': key, 'Content-Type':'application/json'}, body: JSON.stringify({ icon: '' })});
        }
        // Upload newly added images and build new list
        const addedNames = [];
        for (const f of state.addedFiles){
          const buf = await f.arrayBuffer();
          const up = await fetch('/api/v1/extensions/'+encodeURIComponent(id)+'/assets', { method:'POST', headers:{'X-User-Key': key}, body: new Uint8Array(buf)});
          if(!up.ok){ alert('Image upload failed'); return; }
          const jj = await up.json(); let dd=jj&&jj.data?jj.data:jj; if(typeof dd==='string'){ try{ dd=JSON.parse(dd);}catch(e){} }
          if (dd && dd.name) addedNames.push(dd.name);
        }
        const keptBase = state.baseImages.filter(n=> !state.removedBase.has(n));
        const images = keptBase.concat(addedNames);
        const body = {
          title: document.getElementById('ext_name').value,
          version: document.getElementById('ext_version').value,
          author: document.getElementById('ext_author').value,
          description: document.getElementById('ext_description').value,
          categories: tokens.cats.slice(),
          platforms: tokens.plats.slice(),
          tags: tokens.tags.slice(),
          images
        };
        const r = await fetch('/api/v1/extensions/'+encodeURIComponent(id), { method:'PUT', headers:{'X-User-Key': key, 'Content-Type':'application/json'}, body: JSON.stringify(body)});
        if(r.ok){ host.removeChild(wrap); await loadExtensions(); } else { alert('Failed to save extension'); }
      };
    }
    window.addEventListener('DOMContentLoaded', async ()=>{ await ensureAdmin(); await loadUsers(); await loadExtensions(); });
  </script>
</head>
<body>
)HTML" + buildHeaderHtml() +
                      R"HTML(
  <div class="wrap">
    <a href="/browser/marketplace" style="color:#4da3ff;text-decoration:none">← Back to Marketplace</a>
    <h1>🛠️ Admin</h1>
    <h3>Users</h3>
    <table>
      <thead><tr style="text-align:left;color:#9aa4b2"><th>Username</th><th>Name</th><th>Email</th><th>Verified</th><th>Pwd Reset</th><th>Created</th><th></th></tr></thead>
      <tbody id="usersBody"><tr><td colspan="7" class="muted">Loading…</td></tr></tbody>
    </table>
    <h3 style="margin-top:20px">Extensions</h3>
    <table>
      <thead><tr style="text-align:left;color:#9aa4b2"><th>ID</th><th>Title</th><th>Version</th><th>Author</th><th></th></tr></thead>
      <tbody id="extBody"><tr><td colspan="5" class="muted">Loading…</td></tr></tbody>
    </table>
  </div>
  <div id="editorHost" class="wrap" style="margin-top:10px"></div>
)HTML" + buildFooterHtml() +
                      R"HTML(
</body>
</html>)HTML";

        HttpResponse r;
        r.statusCode = 200;
        r.contentType = "text/html; charset=utf-8";
        r.body = html;
        r.setCors();
        return r;
    }
    // Shared layout builders
    String BrowserUiHandler::buildSharedStyles() const
    {
        return R"CSS(
    :root { --bg:#0f1115; --panel:#151922; --text:#e6e6e6; --muted:#9aa4b2; --accent:#4da3ff; }
    *{box-sizing:border-box}
    body{margin:0;background:var(--bg);color:var(--text);font:14px/1.5 -apple-system,BlinkMacSystemFont,Segoe UI,Roboto,Helvetica,Arial}
    header{position:sticky;top:0;background:linear-gradient(180deg,#0f1115,rgba(15,17,21,.9));backdrop-filter:saturate(140%) blur(8px);z-index:10;border-bottom:1px solid #202636}
    .wrap{max-width:1200px;margin:0 auto;padding:16px}
    .toolbar{display:flex;gap:12px;align-items:center}
    .brand{display:flex;align-items:center;gap:10px;margin-right:auto}
    .brand imageBuffer{width:22px;height:22px;border-radius:4px}
    .user{position:relative}
    #userIcon{width:28px;height:28px;border-radius:50%;background:#232b3d;padding:4px;cursor:pointer}
    #adminIcon{width:28px;height:28px;border-radius:6px;background:#232b3d;padding:4px;cursor:pointer}
    .menu{position:absolute;right:0;top:36px;background:var(--panel);border:1px solid #1e2432;border-radius:8px;min-width:180px;display:none;box-shadow:0 8px 24px rgba(0,0,0,.45)}
    .menu.open{display:block}
    .menu .header{padding:10px 12px;color:#9aa4b2;border-bottom:1px solid #1e2432}
    .menu a,.menu button{display:block;width:100%;text-align:left;padding:10px 12px;border:0;background:transparent;color:var(--text);cursor:pointer}
    .menu a:hover,.menu button:hover{background:#232b3d}
    footer{padding:16px;color:var(--muted);text-align:center}
    .muted{color:var(--muted)}
    button{background:var(--accent);border:0;color:#08111f;padding:8px 10px;border-radius:6px;cursor:pointer;font-weight:600}
    button.secondary{background:#232b3d;color:var(--text)}
    )CSS";
    }

    String BrowserUiHandler::buildUserMenuScript() const
    {
        return R"JS(
    function setCookie(n,v,days){ try{ const d=new Date(); d.setTime(d.getTime()+((days||365)*24*60*60*1000)); document.cookie=n+'='+encodeURIComponent(v)+'; expires='+d.toUTCString()+'; path=/'; }catch(e){} }
    function getCookie(n){ try{ return document.cookie.split('; ').reduce((a,c)=>{ const [k,...r]=c.split('='); a[k]=decodeURIComponent(r.join('=')); return a; },{})[n]||''; }catch(e){ return ''; } }
    function delCookie(n){ try{ document.cookie=n+'=; expires=Thu, 01 Jan 1970 00:00:00 GMT; path=/'; }catch(e){} }
    function getUserKey(){ try{ return localStorage.getItem('mosaic_user_key')||getCookie('mosaic_user_key')||''; }catch(e){ return getCookie('mosaic_user_key')||''; } }
    function setUserKey(k){ try{ if(k){ localStorage.setItem('mosaic_user_key',k);} else { localStorage.removeItem('mosaic_user_key'); } }catch(e){} try{ if(k){ setCookie('mosaic_user_key',k,365);} else { delCookie('mosaic_user_key'); } }catch(e){} }
    function toggleUserMenu(){ const dd=document.getElementById('userMenuDropdown'); if(!dd) return; dd.classList.toggle('open'); }
    function closeUserMenu(){ const dd=document.getElementById('userMenuDropdown'); if(dd) dd.classList.remove('open'); }
    document.addEventListener('click', (e)=>{ const user=document.getElementById('user'); if(!user) return; if(!user.contains(e.target)) closeUserMenu(); });
    async function renderUserMenu(){
      const dd = document.getElementById('userMenuDropdown'); if(!dd) return;
      const key = getUserKey();
      if(key){
        let header = '';
        let isAdmin = false;
        try{
          const r = await fetch('/api/v1/account', { headers: { 'X-User-Key': key }});
          if (!r.ok){ setUserKey(''); }
          const j = await r.json();
          if (j && j.data){ let d=j.data; if(typeof d==='string'){ try{ d=JSON.parse(d);}catch(e){} } header = d.username || d.email || ''; isAdmin = !!d.isAdmin; }
        }catch(e){}
        const headHtml = header ? ('<div class="header">'+header+'</div>') : '';
        dd.innerHTML = headHtml + '<a href="/browser/account">My Account</a><button id="signOutBtn">Sign Out</button>';
        // Set tooltip on user image
        try{
          const userIcon = document.getElementById('userIcon');
          if(userIcon){
            // Prefer Name if available from account endpoint
            const key2 = getUserKey();
            if(key2){
              fetch('/api/v1/account', { headers: { 'X-User-Key': key2 }})
                .then(r=>r.json()).then(j=>{
                  let d=j&&j.data?j.data:j; if(typeof d==='string'){ try{ d=JSON.parse(d);}catch(e){} }
                  const t = (d && (d.name||d.username||d.email)) ? (d.name||d.username||d.email) : (header||'');
                  userIcon.title = (t||'').trim();
                }).catch(()=>{ userIcon.title = (header||'').trim(); });
            } else {
              userIcon.title = (header||'').trim();
            }
          }
          const adminBtn = document.getElementById('adminBtn'); if(adminBtn){ adminBtn.title = 'Admin'; }
        }catch(e){}
        setTimeout(()=>{ const b=document.getElementById('signOutBtn'); if(b){ b.onclick=()=>{ setUserKey(''); closeUserMenu(); window.location.reload(); }; } },0);
      } else {
        dd.innerHTML = '<a href="/browser/account">Sign In</a><a href="/browser/create-account">Create Account</a>';
      }
    }
    window.addEventListener('DOMContentLoaded', renderUserMenu);
    )JS";
    }

    String BrowserUiHandler::buildHeaderHtml() const
    {
        return R"HDR(
  <header>
    <div class="wrap">
      <div class="toolbar">
        <div class="brand">
          <imageBuffer src="/Content/Images/App.png" alt="Mosaic"/>
          <span class="muted">Mosaic</span>
        </div>
        <div class="spacer"></div>
        <div class="user" id="user">
          <imageBuffer id="userIcon" src="/Content/Images/user.png" alt="User" onclick="toggleUserMenu()" title="" />
          <a id="adminBtn" href="/browser/admin" title="Admin">
            <imageBuffer id="adminIcon" src="/Content/Images/toolbox.png" alt="Admin"/>
          </a>
          <div class="menu" id="userMenuDropdown"></div>
        </div>
      </div>
    </div>
  </header>
    )HDR";
    }

    String BrowserUiHandler::buildFooterHtml() const
    {
        std::time_t const t = std::time(nullptr);
        std::tm const* tmPtr = std::localtime(&t);
        int const year = tmPtr ? (tmPtr->tm_year + 1900) : 1970;
        return String(
                   "  <footer>\n"
                   "    Mosaic · © ") +
               StringUtilities::toString(year) + " Julien Delezenne\n  </footer>\n    ";
    }

    HttpResponse BrowserUiHandler::marketplacePage(HttpRequest const& request)
    {
        HttpResponse response;
        response.statusCode = 200;
        response.contentType = "text/html; charset=utf-8";
        response.body = buildMarketplaceHtml();
        return response;
    }

    String BrowserUiHandler::buildMarketplaceHtml() const
    {
        // Self-contained HTML using REST API
        return R"HTML(<!DOCTYPE html>
<html lang="en">
<head>
  <meta charset="utf-8" />
  <meta name="viewport" content="width=device-width, initial-scale=1" />
  <title>Mosaic Marketplace</title>
  <link rel="icon" href="/favicon.ico" type="image/x-icon" />
  <style>
    /* shared */
    )HTML" +
               buildSharedStyles() + R"HTML(
    /* page-specific */
    input[type="search"], select{background:#0e1320;border:1px solid #2a3142;color:var(--text);padding:8px 10px;border-radius:6px;outline:none;min-width:180px}
    .grid{display:grid;grid-template-columns:repeat(auto-fill,minmax(260px,1fr));gap:16px;padding:16px}
    .spacer{flex:1}
    .card{background:var(--panel);border:1px solid #1e2432;border-radius:10px;overflow:hidden;display:flex;flex-direction:column}
    .thumb{height:120px;background:#0e1320;display:flex;align-items:center;justify-content:center}
    .thumb imageBuffer{max-width:100%;max-height:100%}
    .content{padding:12px;display:flex;flex-direction:column;gap:8px}
    .title{font-weight:600}
    .muted{color:var(--muted)}
    .muted a{color:var(--muted);text-decoration:none}
    .muted a:hover{color:var(--accent);text-decoration:underline}
    .row{display:flex;justify-content:space-between;gap:8px;flex-wrap:wrap}
    button{background:var(--accent);border:0;color:#08111f;padding:8px 10px;border-radius:6px;cursor:pointer;font-weight:600}
    button.secondary{background:#232b3d;color:var(--text)}
    .pill{background:#232b3d;color:#c9d4e3;border-radius:999px;padding:2px 8px;font-size:12px}
    .order{background:#232b3d;color:#c9d4e3;padding:8px 10px;border-radius:6px;border:1px solid #2a3142;cursor:pointer}
  </style>
  <script>
    )HTML" +
               buildUserMenuScript() + R"HTML(
    const apiBase = '/api/v1';
    const defaultIcon = '/Content/Images/Extension.png';
    function setCookie(n,v,days){ try{ const d=new Date(); d.setTime(d.getTime()+((days||365)*24*60*60*1000)); document.cookie=n+'='+encodeURIComponent(v)+'; expires='+d.toUTCString()+'; path=/'; }catch(e){} }
    function getCookie(n){ try{ return document.cookie.split('; ').reduce((a,c)=>{ const [k,...r]=c.split('='); a[k]=decodeURIComponent(r.join('=')); return a; },{})[n]||''; }catch(e){ return ''; } }
    function delCookie(n){ try{ document.cookie=n+'=; expires=Thu, 01 Jan 1970 00:00:00 GMT; path=/'; }catch(e){} }
    function getUserKey(){ try{ return localStorage.getItem('mosaic_user_key')||getCookie('mosaic_user_key')||''; }catch(e){ return getCookie('mosaic_user_key')||''; } }
    function setUserKey(k){ try{ if(k){ localStorage.setItem('mosaic_user_key',k);} else { localStorage.removeItem('mosaic_user_key'); } }catch(e){} try{ if(k){ setCookie('mosaic_user_key',k,365);} else { delCookie('mosaic_user_key'); } }catch(e){} }
    async function renderUserMenu(){
      const dd = document.getElementById('userMenuDropdown');
      if(!dd) return;
      const key = getUserKey();
      if(key){
        let header = '';
        try{
          const r = await fetch('/api/v1/account', { headers: { 'X-User-Key': key }});
          const j = await r.json();
          if (!r.ok){ setUserKey(''); }
          if (j && j.data){ let d=j.data; if(typeof d==='string'){ try{ d=JSON.parse(d);}catch(e){} } header = d.username || d.email || ''; }
        }catch(e){}
        const headHtml = header ? ('<div class="header">'+header+'</div>') : '';
        dd.innerHTML = headHtml + '<a href="/browser/account">My Account</a><button id="signOutBtn">Sign Out</button>';
        setTimeout(()=>{ const b=document.getElementById('signOutBtn'); if(b){ b.onclick=()=>{ setUserKey(''); closeUserMenu(); renderUserMenu(); }; } },0);
      } else {
        dd.innerHTML = '<a href="/browser/account">Sign In</a><a href="/browser/account">Create Account</a>';
      }
    }
    function toggleUserMenu(){ const dd=document.getElementById('userMenuDropdown'); if(!dd) return; dd.classList.toggle('open'); }
    function closeUserMenu(){ const dd=document.getElementById('userMenuDropdown'); if(dd) dd.classList.remove('open'); }
    document.addEventListener('click', (e)=>{ const user=document.getElementById('user'); if(!user) return; if(!user.contains(e.target)) closeUserMenu(); });
    async function fetchJson(url){ const r = await fetch(url); if(!r.ok) throw new Error('HTTP '+r.status); return r.json(); }
    function normalizeData(d){ try{ if(Array.isArray(d)) return d; if(d && typeof d==='object') return d; if(typeof d==='string' && d.length) return JSON.parse(d); }catch(e){} return []; }
    function resolveIconUrl(id, icon){
      if(!icon) return '';
      if(icon.startsWith('/api/')) return icon; // already a valid API path
      if(icon.startsWith('http://') || icon.startsWith('https://')) return icon;
      const file = icon.split('/').pop().replace(/^\/+/, '');
      return `/api/v1/images/${encodeURIComponent(id)}/${encodeURIComponent(file)}`;
    }
    function h(tag, attrs={}, ...children){
      const el=document.createElement(tag);
      for(const [k,v] of Object.entries(attrs)){
        if(k==='class') el.className=v;
        else if(k==='html') el.innerHTML=v;
        else if(k.startsWith('on') && typeof v==='function') el.addEventListener(k.slice(2), v);
        else el.setAttribute(k,v);
      }
      children.flat().forEach(c=> el.append(c&&c.nodeType?c:document.createTextNode(c==null?'':c)));
      return el;
    }
    function ratingStars(value){
      const v = Math.round((value||0));
      const wrap = document.createElement('span');
      for(let i=1;i<=5;i++){
        const imageBuffer = document.createElement('imageBuffer');
        imageBuffer.src = i<=v ? '/Content/Images/star.png' : '/Content/Images/empty-star.png';
        imageBuffer.alt = i<=v ? '*' : 'o';
        imageBuffer.width = 14; imageBuffer.height = 14; imageBuffer.style.verticalAlign='text-bottom'; imageBuffer.style.marginRight='2px';
        wrap.appendChild(imageBuffer);
      }
      return wrap;
    }
    function buildCard(ext){
      const imageBuffer = resolveIconUrl(ext.id, ext.icon||'');
      const dlUrl = `/api/v1/extensions/${encodeURIComponent(ext.id)}/download/${encodeURIComponent((ext.platforms&&ext.platforms[0])||'any')}`;
      return h('div',{class:'card'},
        h('div',{class:'thumb'}, (function(){
          const el = document.createElement('imageBuffer');
          el.src = imageBuffer || defaultIcon;
          el.alt = ext.title||ext.name||'Extension';
          el.onerror = ()=>{ el.onerror=null; el.src = defaultIcon; };
          return el;
        })()),
        h('div',{class:'content'},
          h('div',{class:'title'}, ext.title||ext.name),
          h('div',{class:'muted'}, h('a',{href:'#', onclick:(e)=>{e.preventDefault(); const a=ext.author||''; const el=document.getElementById('author'); if(el){ el.value=a; } applyFilters();}}, ext.author||'Unknown')),
          h('div',{class:'row'}, ratingStars(ext.rating||0), (function(){ const cnt=(ext.downloadCount||0); return h('span',{class:'pill'}, cnt+' '+(cnt===1?'download':'downloads')); })()),
          h('div',{class:'muted'}, (ext.description||'').slice(0,120)),
          h('div',{class:'row'},
            h('button',{onclick:()=>window.location.href=dlUrl}, 'Download'),
            h('button',{class:'secondary',onclick:()=>openDetails(ext)}, 'Details')
          )
        )
      );
    }
    function renderList(container, items){ container.innerHTML=''; items.forEach(x=> container.appendChild(buildCard(x))); }
    async function load(){
      await renderUserMenu();
      const params = new URLSearchParams(window.location.search);
      const q = params.get('q')||''; const category=params.get('category')||''; const sort=params.get('sort')||'name'; const author=params.get('author')||'';
      const asc=(params.get('asc')??'true')==='true'?'true':'false';
      const endpoint = q ? 'search' : 'extensions';
      const url = `${apiBase}/${endpoint}?${new URLSearchParams({ q, category, author, sort, asc })}`;
      const res = await fetchJson(url);
      const data = normalizeData(res.data);
      const grid = document.getElementById('grid');
      renderList(grid, data);
      const catSel=document.getElementById('category');
      try{ const cats = await fetchJson(`${apiBase}/categories`); const list = normalizeData(cats.data); catSel.innerHTML='<option value="">All categories</option>' + list.map(c=>'<option>'+c+'</option>').join(''); catSel.value=category; }catch(e){}
      document.getElementById('q').value=q;
      document.getElementById('sort').value=sort;
      const authorInput = document.getElementById('author'); if(authorInput) authorInput.value = author;
      const orderSel=document.getElementById('order'); if(orderSel){ orderSel.value=asc; }
    }
    function applyFilters(){
      const q=document.getElementById('q').value.trim();
      const category=document.getElementById('category').value;
      const sort=document.getElementById('sort').value;
      const author=document.getElementById('author')?.value||'';
      const asc=document.getElementById('order').value||'true';
      const p=new URLSearchParams({q,category,author,sort,asc});
      window.history.replaceState(null,'',`?${p.toString()}`); load();
    }
    function openDetails(ext){ window.location.href = `/browser/marketplace/${encodeURIComponent(ext.id)}`; }
    window.addEventListener('DOMContentLoaded', load);
  </script>
</head>
<body>
  )HTML" + buildHeaderHtml() +
               R"HTML(
    <div class="wrap">
      <div class="toolbar">
        <input id="q" type="search" placeholder="Search extensions" onkeydown="if(event.key==='Enter')applyFilters()" />
        <input id="author" type="search" placeholder="Author" onkeydown="if(event.key==='Enter')applyFilters()" />
        <select id="category" onchange="applyFilters()"><option>Loading...</option></select>
        <select id="sort" onchange="applyFilters()">
          <option value="name">Name</option>
          <option value="rating">Rating</option>
          <option value="downloads">Downloads</option>
          <option value="updated">Updated</option>
        </select>
        <select id="order" onchange="applyFilters()">
          <option value="true">Ascending</option>
          <option value="false">Descending</option>
        </select>
      </div>
    </div>
  </header>
  <main class="wrap">
    <div id="meta" class="muted"></div>
    <div id="grid" class="grid"></div>
  </main>
  )HTML" + buildFooterHtml() +
               R"HTML(
</body>
</html>)HTML";
    }

    HttpResponse BrowserUiHandler::detailsPage(HttpRequest const& request)
    {
        const String id = request.getPathParam("id");
        HttpResponse response;
        response.statusCode = 200;
        response.contentType = "text/html; charset=utf-8";
        response.body = buildDetailsHtml(id);
        return response;
    }

    String BrowserUiHandler::buildDetailsHtml(String const& id) const
    {
        return R"HTML(<!DOCTYPE html>
<html lang="en">
<head>
  <meta charset="utf-8" />
  <meta name="viewport" content="width=device-width, initial-scale=1" />
  <title>Mosaic Marketplace - Details</title>
  <link rel="icon" href="/favicon.ico" type="image/x-icon" />
  <style>
    body{margin:0;background:#0f1115;color:#e6e6e6;font:14px/1.5 -apple-system,BlinkMacSystemFont,Segoe UI,Roboto,Helvetica,Arial}
    .wrap{max-width:900px;margin:0 auto;padding:16px}
    header{background:#0f1115;border-bottom:1px solid #202636;position:sticky;top:0}
    a{color:#4da3ff;text-decoration:none}
    .hero{display:flex;gap:16px;align-items:flex-start}
    .hero h1{margin:0}
    .hero imageBuffer.icon{width:96px;height:96px;background:#0e1320;border:1px solid #1e2432;border-radius:10px}
    .meta{color:#9aa4b2}
    .images{display:flex;gap:8px;margin-top:20px;flex-wrap:wrap}
    .images imageBuffer{max-height:160px;border-radius:8px;border:1px solid #1e2432}
    .chips{display:flex;gap:8px;flex-wrap:wrap;margin-top:8px}
    .pill{background:#232b3d;color:#c9d4e3;border-radius:999px;padding:2px 8px;font-size:12px;margin-right:6px}
    button{background:#4da3ff;border:0;color:#08111f;padding:10px 14px;border-radius:8px;cursor:pointer;font-weight:700}
    .lightbox{position:fixed;inset:0;background:rgba(0,0,0,.85);display:none;align-items:center;justify-content:center;z-index:9999;padding:24px}
    .lightbox imageBuffer{max-width:90vw;max-height:90vh;border-radius:10px;box-shadow:0 10px 30px rgba(0,0,0,.6)}
  </style>
  <script>
    const apiBase = '/api/v1';
    const extId = decodeURIComponent(location.pathname.split('/').pop());
    function starImgs(v){ const wrap=document.createElement('span'); for(let i=1;i<=5;i++){ const im=document.createElement('imageBuffer'); im.src=i<=v?'/Content/Images/star.png':'/Content/Images/empty-star.png'; im.width=16; im.height=16; im.style.verticalAlign='text-bottom'; im.style.marginRight='2px'; wrap.appendChild(im);} return wrap; }
    function h(tag, attrs={}, ...children){
      const el=document.createElement(tag);
      for(const [k,v] of Object.entries(attrs)){
        if(k==='class') el.className=v;
        else if(k==='html') el.innerHTML=v;
        else if(k.startsWith('on') && typeof v==='function') el.addEventListener(k.slice(2), v);
        else el.setAttribute(k,v);
      }
      children.flat().forEach(c=> el.append(c&&c.nodeType?c:document.createTextNode(c==null?'':c)));
      return el;
    }
    function resolveIconUrl(id, icon){ if(!icon) return ''; const file=icon.split('/').pop().replace(/^\/+/, ''); return `/api/v1/images/${encodeURIComponent(id)}/${encodeURIComponent(file)}`; }
    async function load(){
      const res = await (await fetch(`${apiBase}/extensions/${encodeURIComponent(extId)}`)).json();
      const ext = res.data ? (typeof res.data==='string'? JSON.parse(res.data): res.data) : null;
      if(!ext){ document.getElementById('content').textContent='Extension not found'; return; }
      const icon = resolveIconUrl(ext.id, ext.icon||'');
      const ratingRow = (function(){ const cnt=(ext.downloadCount||0); return h('div',{}, starImgs(Math.round(ext.rating||0)), h('span',{class:'pill'}, cnt+' '+(cnt===1?'download':'downloads'))); })();
      const categoriesRow = (ext.categories && ext.categories.length)
        ? h('div',{class:'chips'}, ...ext.categories.map(c=> h('span',{class:'pill'}, c)))
        : h('div');
      const desc = h('p',{}, ext.description||'No description');
      const downloadBtn = h('div',{}, h('button',{onclick:()=>{window.location.href=`${apiBase}/extensions/${encodeURIComponent(ext.id)}/download/${encodeURIComponent((ext.platforms&&ext.platforms[0])||'any')}`;}}, 'Download'));

      const right = h('div',{},
        h('h1',{}, ext.title||ext.name),
        h('div',{class:'meta'}, `${ext.author||'Unknown'}`),
        ratingRow,
        categoriesRow,
        desc,
        downloadBtn
      );
      const hero = h('div',{class:'hero'},
        (function(){ const imageBuffer=document.createElement('imageBuffer'); imageBuffer.className='icon'; imageBuffer.src = icon || defaultIcon; imageBuffer.alt = ext.title||ext.name||'Extension'; imageBuffer.onerror=()=>{imageBuffer.onerror=null; imageBuffer.src=defaultIcon;}; return imageBuffer; })(),
        right
      );
      document.getElementById('content').appendChild(hero);
      if (ext.images && ext.images.length){
        const imageBuffers = h('div',{class:'images'});
        ext.images.forEach(fn=>{ 
          const file=fn.split('/').pop(); 
          const src = `${apiBase}/images/${encodeURIComponent(ext.id)}/${encodeURIComponent(file)}`;
          const thumb = h('imageBuffer',{src});
          thumb.style.cursor='zoom-in';
          thumb.addEventListener('click',()=>showImage(src));
          imageBuffers.appendChild(thumb);
        });
        document.getElementById('content').appendChild(imageBuffers);
      }
    }
    function showImage(src){
      let lb = document.getElementById('lightbox');
      if(!lb){
        lb = document.createElement('div');
        lb.id = 'lightbox';
        lb.className = 'lightbox';
        lb.addEventListener('click', ()=> lb.remove());
        document.body.appendChild(lb);
      }
      lb.innerHTML = '';
      const imageBuffer = document.createElement('imageBuffer');
      imageBuffer.src = src;
      lb.appendChild(imageBuffer);
      lb.style.display = 'flex';
      const esc = (e)=>{ if(e.key==='Escape'){ lb.remove(); window.removeEventListener('keydown', esc);} };
      window.addEventListener('keydown', esc);
    }
    window.addEventListener('DOMContentLoaded', load);
  </script>
</head>
<body>
  <header>
    <div class="wrap">
      <a href="/browser/marketplace">← Back</a>
    </div>
  </header>
  <main class="wrap" id="content"></main>
</body>
</html>)HTML";
    }

    HttpResponse BrowserUiHandler::verifyPage(HttpRequest const& request)
    {
        String token = request.getQueryParam("token");
        HttpResponse response;
        response.statusCode = 200;
        response.contentType = "text/html; charset=utf-8";
        response.body = buildVerifyHtml(token);
        return response;
    }

    String BrowserUiHandler::buildVerifyHtml(String const& token) const
    {
        return R"HTML(<!DOCTYPE html>
<html lang="en">
<head>
  <meta charset="utf-8" />
  <meta name="viewport" content="width=device-width, initial-scale=1" />
  <title>✉️ Mosaic - Account Verification</title>
  <style>
    /* shared */
    )HTML" +
               buildSharedStyles() + R"HTML(
    /* page-specific */
    .wrap{max-width:700px;margin:0 auto;padding:20px}
    .panel{background:#151922;border:1px solid #1e2432;border-radius:10px;padding:16px;margin-top:16px}
  </style>
  <script>
    )HTML" +
               buildUserMenuScript() + R"HTML(
    async function verify(){
      const params = new URLSearchParams(window.location.search);
      const token = params.get('token')||'';
      if(!token){ document.getElementById('status').textContent='Missing token'; return; }
      try{
        const r = await fetch('/api/v1/account/verify?token='+encodeURIComponent(token));
        const j = await r.json();
        const ok = j && j.data && j.data.verified===true;
        document.getElementById('status').textContent = ok ? 'Verified' : 'Invalid or expired verification link';
      }catch(e){ document.getElementById('status').textContent='Verification failed'; }
    }
    window.addEventListener('DOMContentLoaded', verify);
  </script>
</head>
<body>
  )HTML" + buildHeaderHtml() +
               R"HTML(
  <div class="wrap">
    <h1>✉️ Account Verification</h1>
    <div class="panel">
      <div id="status">Verifying...</div>
    </div>
  </div>
  )HTML" + buildFooterHtml() +
               R"HTML(
</body>
</html>)HTML";
    }

    HttpResponse BrowserUiHandler::accountPage(HttpRequest const& request)
    {
        HttpResponse response;
        response.statusCode = 200;
        response.contentType = "text/html; charset=utf-8";
        response.body = buildAccountHtml();
        return response;
    }

    HttpResponse BrowserUiHandler::createAccountPage(HttpRequest const& request)
    {
        HttpResponse response;
        response.statusCode = 200;
        response.contentType = "text/html; charset=utf-8";
        response.body = buildCreateAccountHtml();
        return response;
    }

    String BrowserUiHandler::buildAccountHtml() const
    {
        return R"HTML(<!DOCTYPE html>
<html lang="en">
<head>
  <meta charset="utf-8" />
  <meta name="viewport" content="width=device-width, initial-scale=1" />
  <title>👤 My Account - Mosaic</title>
  <style>
    /* shared */
    )HTML" +
               buildSharedStyles() + R"HTML(
    /* page-specific */
    .wrap{max-width:700px;margin:0 auto;padding:20px}
    input,button{background:#0e1320;border:1px solid #2a3142;color:#e6e6e6;padding:10px;border-radius:6px}
    button{background:#4da3ff;color:#08111f;border:0;font-weight:700;cursor:pointer}
    .row{display:flex;gap:10px;align-items:center;margin:8px 0}
    .panel{background:#151922;border:1px solid #1e2432;border-radius:10px;padding:16px;margin-top:16px}
    .danger{background:#23181a;border-color:#3a2327}
  </style>
  <script>
    )HTML" +
               buildUserMenuScript() + R"HTML(
    let signedIn = false;
    let account = { email:'', username:'', userKey:'' };
    function setMsg(text, kind){
      const el = document.getElementById('msg'); if(!el) return;
      el.textContent = text||'';
      if (kind==='error') el.style.color = '#ff8080';
      else if (kind==='success') el.style.color = '#80ff80';
      else if (kind==='warn') el.style.color = '#ffd070';
      else el.style.color = '#9aa4b2';
    }
    function setMsgAt(id, text, kind){
      const el = document.getElementById(id); if(!el) return;
      el.textContent = text||'';
      if (kind==='error') el.style.color = '#ff8080';
      else if (kind==='success') el.style.color = '#80ff80';
      else if (kind==='warn') el.style.color = '#ffd070';
      else el.style.color = '#9aa4b2';
    }
    async function loadActivity(){
      const key = getUserKey(); if(!key) return;
      try{
        const r = await fetch('/api/v1/account/activity', { headers: { 'X-User-Key': key }});
        const j = await r.json();
        if (r.ok && j && j.data){
          let d=j.data; if(typeof d==='string'){ try{ d=JSON.parse(d);}catch(e){} }
          const rated = Array.isArray(d.rated) ? d.rated : [];
          const purchased = Array.isArray(d.purchased) ? d.purchased : [];
          const ratedTable = document.getElementById('ratedTable');
          const ratedWrap = document.getElementById('ratedTableWrap');
          const ratedEmpty = document.getElementById('ratedEmpty');
          const purchasedTable = document.getElementById('purchasedTable');
          const purchasedWrap = document.getElementById('purchasedTableWrap');
          const purchasedEmpty = document.getElementById('purchasedEmpty');
          if(ratedTable && ratedWrap && ratedEmpty){
            ratedTable.innerHTML = rated.map(e=>{
              const icon = e.icon ? `/api/v1/images/${encodeURIComponent(e.id)}/${encodeURIComponent((e.icon||'').split('/').pop())}` : '/Content/Images/Extension.png';
              const title = e.title||e.name;
              const date = e.activityAt||'';
              const rate = e.rating||0;
              return `<tr>
                <td style="padding:6px 4px"><imageBuffer src="${icon}" alt="" style="width:18px;height:18px;vertical-align:middle;border-radius:4px;border:1px solid #1e2432;background:#0e1320;margin-right:6px"/> <a href="/browser/marketplace/${encodeURIComponent(e.id)}">${title}</a></td>
                <td style="padding:6px 4px">${rate}</td>
                <td style="padding:6px 4px">${date}</td>
                <td style="padding:6px 4px"><button class="secondary" onclick="clearRating('${e.id}')">🧹 Clear</button></td>
              </tr>`;
            }).join('');
            if(!rated.length){ ratedWrap.style.display='none'; ratedEmpty.style.display='block'; }
            else { ratedWrap.style.display='table'; ratedEmpty.style.display='none'; }
          }
          if(purchasedTable && purchasedWrap && purchasedEmpty){
            purchasedTable.innerHTML = purchased.map(e=>{
              const icon = e.icon ? `/api/v1/images/${encodeURIComponent(e.id)}/${encodeURIComponent((e.icon||'').split('/').pop())}` : '/Content/Images/Extension.png';
              const title = e.title||e.name;
              const date = e.activityAt||'';
              return `<tr>
                <td style="padding:6px 4px"><imageBuffer src="${icon}" alt="" style="width:18px;height:18px;vertical-align:middle;border-radius:4px;border:1px solid #1e2432;background:#0e1320;margin-right:6px"/> <a href="/browser/marketplace/${encodeURIComponent(e.id)}">${title}</a></td>
                <td style="padding:6px 4px">${date}</td>
              </tr>`;
            }).join('');
            if(!purchased.length){ purchasedWrap.style.display='none'; purchasedEmpty.style.display='block'; }
            else { purchasedWrap.style.display='table'; purchasedEmpty.style.display='none'; }
          }
        }
      }catch(e){}
    }
    async function signin(){
      const email = (document.getElementById('email').value||'').trim();
      const password = (document.getElementById('password').value||'');
      if(!email || !password){ setMsgAt('signinMsg','Enter email and password','warn'); return; }
      try{
        const res = await fetch('/api/v1/account/login', { method:'POST', headers:{'Content-Type':'application/json'}, body: JSON.stringify({email, password})});
        const j = await res.json();
        if(res.ok && j && j.data){
          let data = j.data; if(typeof data === 'string'){ try{ data = JSON.parse(data); }catch(e){} }
          if(data && data.userKey){
            setMsgAt('signinMsg','Signed in','success');
            const del = document.getElementById('deletePanel');
            if (del) del.style.display = 'block';
            signedIn = true;
            account = { email: data.email||email, username: data.username||'', userKey: data.userKey };
            setUserKey(account.userKey);
            renderUserMenu();
            const signPanel = document.getElementById('signinPanel');
            const infoPanel = document.getElementById('infoPanel');
            if(signPanel) signPanel.style.display = 'none';
            if(infoPanel){
              infoPanel.style.display = 'block';
              document.getElementById('infoEmail').textContent = account.email;
              document.getElementById('infoUsername').textContent = account.username||'(no username)';
            }
          } else {
            setMsgAt('signinMsg','Invalid email or password','error');
          }
        } else {
          // 409 = Password reset required => open reset panel and use token if provided, else request email reset
          if (res.status === 409){
            const panel = document.getElementById('resetPanel'); if(panel) panel.style.display='block';
            const em=document.getElementById('resetEmail'); if(em) em.value=email;
            let data = j && j.data ? j.data : null; if(typeof data === 'string'){ try{ data = JSON.parse(data); }catch(e){} }

            if (data && data.resetToken){
              // Navigate to reset flow with token (no SMTP needed)
              window.location.href = '/browser/account?reset='+encodeURIComponent(data.resetToken);
            } else {
              try{ await requestReset(); }catch(e){}
            }
          } else if (res.status === 403){
            // Verification pending => offer resend
            const sm = document.getElementById('signinMsg');
            if (sm){ sm.innerHTML = '';
              const b = document.createElement('button'); b.textContent = 'Resend verification email';
              b.onclick = async ()=>{
                try{
                  const r2 = await fetch('/api/v1/account/verify/resend', { method:'POST', headers:{'Content-Type':'application/json'}, body: JSON.stringify({ email })});
                  if (r2.ok){ sm.textContent = 'Verification email sent'; sm.style.color = '#80ff80'; }
                  else { sm.textContent = 'Failed to resend verification'; sm.style.color = '#ff8080'; }
                }catch(e){ sm.textContent='Failed to resend verification'; sm.style.color='#ff8080'; }
              };
              sm.appendChild(b);
            }
          }
          else if (res.status === 401){
            setMsgAt('signinMsg','Invalid email or password','error');
          }
          else{
            setMsgAt('signinMsg', (j && j.message) ? j.message : 'Sign in failed','error');
          }
        }
      }catch(e){ setMsgAt('signinMsg','Sign in failed','error'); }
    }
    async function handleResetToken(){
      const params = new URLSearchParams(window.location.search);
      const token = params.get('reset')||'';
      if(!token) return;
      const panel = document.getElementById('signinPanel'); if(panel) panel.style.display='none';
      const info = document.getElementById('infoPanel'); if(info) info.style.display='none';
      const del = document.getElementById('deletePanel'); if(del) del.style.display='none';
      // Build reset UI
      const wrap = document.createElement('div'); wrap.className='panel';
      wrap.innerHTML = '<h3>🔑 Reset Password</h3>'+
        '<div class="row"><strong style="min-width:90px">Email</strong> <span id="resetEmailView"></span></div>'+
        '<div class="row"><label style="min-width:90px">New password</label><input id="resetNewPwd" type="password" placeholder="At least 8 characters" style="flex:1"/></div>'+
        '<div id="resetTokenMsg" class="muted" style="margin:6px 0 10px 0"></div>'+
        '<div class="row" style="gap:8px"><button id="doResetBtn">Update Password</button></div>';
      document.querySelector('.wrap').appendChild(wrap);
      const set = (t,k)=>{ const m=document.getElementById('resetTokenMsg'); m.textContent=t; m.style.color = k==='error'?'#ff8080':(k==='success'?'#80ff80':'#9aa4b2'); };
      try{
        const r = await fetch('/api/v1/account/password/reset/inspect?token='+encodeURIComponent(token));
        const j = await r.json().catch(()=>({})); let d=j&&j.data?j.data:j; if(typeof d==='string'){ try{ d=JSON.parse(d);}catch(e){} }

        if(!r.ok || !d || !d.valid){
          wrap.innerHTML = '<h3>🔑 Reset Password</h3><div id="resetTokenMsg" class="muted" style="margin:6px 0 10px 0"></div>';
          set('Invalid or expired reset link','error');
          return;
        }
        document.getElementById('resetEmailView').textContent = d.email || '';
      }catch(e){ set('Invalid or expired reset link','error'); return; }
      document.getElementById('doResetBtn').onclick = async ()=>{
        const next = document.getElementById('resetNewPwd').value||'';
        if(next.length<8){ set('New password must be at least 8 characters','error'); return; }
        try{
          const r2 = await fetch('/api/v1/account/password/reset', { method:'POST', headers:{'Content-Type':'application/json'}, body: JSON.stringify({ token, next })});
          const j2 = await r2.json().catch(()=>({}));
          if(r2.ok){ set('Password updated','success'); setTimeout(()=>{ window.location.href='/browser/account'; }, 800); }
          else { set((j2 && j2.message)? j2.message : 'Failed to update password','error'); }
        }catch(e){ set('Failed to update password','error'); }
      };
    }
    function signout(){
      signedIn = false;
      account = { email:'', username:'', userKey:'' };
      setUserKey('');
      window.location.reload();
    }
    function openReset(e){
      e.preventDefault();
      const p=document.getElementById('resetPanel'); if(p) p.style.display='block';
      const em=document.getElementById('resetEmail'); if(em) em.value='';
      const msg=document.getElementById('resetMsg'); if(msg){ msg.textContent=''; msg.style.color='#9aa4b2'; }
      const sm=document.getElementById('signinMsg'); if(sm){ sm.textContent=''; sm.style.color='#9aa4b2'; }
    }
    function closeReset(){ const p=document.getElementById('resetPanel'); if(p) p.style.display='none'; }
    async function requestReset(){
      const email = (document.getElementById('resetEmail').value||'').trim();
      const m = document.getElementById('resetMsg'); const set=(t,k)=>{ m.textContent=t; m.style.color = k==='error'?'#ff8080':(k==='success'?'#80ff80':'#9aa4b2'); };
      if(!email){ set('Enter your email','error'); return; }
      try{
        const r = await fetch('/api/v1/account/password/reset/request', { method:'POST', headers:{'Content-Type':'application/json'}, body: JSON.stringify({ email })});
        if(r.ok){
          set('If the email exists, a reset link has been sent.','success');
          const p=document.getElementById('resetPanel'); if(p) p.style.display='none';
          const sm = document.getElementById('signinMsg'); if (sm){ sm.textContent = 'If the email exists, a reset link has been sent.'; sm.style.color = '#80ff80'; }
        }
        else { set('Failed to request reset','error'); }
      }catch(e){ set('Failed to request reset','error'); }
    }
    async function deleteAccount(){
      // Inline confirmation: require a second click
      if(!window._delConfirm){ window._delConfirm=true; setMsg('Click Delete Account again to confirm','warn'); return; }
      try{
        // Prefer existing session key; fallback to email/password if provided
        let key = getUserKey();
        let res = null, j = null;
        if (key){
          res = await fetch('/api/v1/account', { method:'DELETE', headers:{'X-User-Key': key}});
          try{ j = await res.json(); }catch(e){}
          if (res.status === 401){ key = ''; }
        }

        if(!key){
          const email = (document.getElementById('email').value||'').trim();
          const password = (document.getElementById('password').value||'');
          if(!email || !password){ setMsg('Enter email and password first','warn'); window._delConfirm=false; return; }
          const loginRes = await fetch('/api/v1/account/login', { method:'POST', headers:{'Content-Type':'application/json'}, body: JSON.stringify({email, password})});
          const loginJson = await loginRes.json();
          let data = loginJson && loginJson.data ? loginJson.data : null;
          if(typeof data === 'string'){ try{ data = JSON.parse(data); }catch(e){} }
          key = data && data.userKey ? data.userKey : '';
          if(!key){ setMsg('Could not authenticate','error'); window._delConfirm=false; return; }
          res = await fetch('/api/v1/account', { method:'DELETE', headers:{'X-User-Key': key}});
          try{ j = await res.json(); }catch(e){}
        }

        if (res && res.ok){
          setMsg((j && j.message) ? j.message : 'Account deleted','success');
          setUserKey('');
          const signPanel = document.getElementById('signinPanel'); if(signPanel) signPanel.style.display='block';
          const infoPanel = document.getElementById('infoPanel'); if(infoPanel) infoPanel.style.display='none';
          const del = document.getElementById('deletePanel'); if(del) del.style.display='none';
        } else {
          setMsg((j && j.message) ? j.message : 'Delete failed','error');
        }
      }catch(e){ setMsg('Delete failed','error'); }
      finally { window._delConfirm=false; }
    }
    async function clearRating(id){
      const key = getUserKey(); if(!key) return;
      try{
        const r = await fetch(`/api/v1/extensions/${encodeURIComponent(id)}/rating`, { method:'DELETE', headers:{'X-User-Key': key }});
        if (r.ok){ await loadActivity(); }
      }catch(e){}
    }
    function openChangePassword(){
      const p = document.getElementById('pwdPanel'); if (p) p.style.display='block';
      const c = document.getElementById('pwdCurrent'); if (c) c.value='';
      const n = document.getElementById('pwdNew'); if (n) n.value='';
      const m = document.getElementById('pwdMsg'); if (m){ m.textContent=''; m.style.color='#9aa4b2'; }
      const am = document.getElementById('accountMsg'); if (am){ am.textContent=''; am.style.color='#9aa4b2'; }
    }
    async function changePassword(){
      const key = getUserKey(); if(!key){ setMsg('Not signed in','error'); return; }
      const current = document.getElementById('pwdCurrent').value||'';
      const next = document.getElementById('pwdNew').value||'';
      const m = document.getElementById('pwdMsg');
      const set = (t,k)=>{ m.textContent=t; m.style.color = k==='error'?'#ff8080':(k==='success'?'#80ff80':'#9aa4b2'); };
      if(current.length===0){ set('Enter your current password','error'); return; }
      if(next.length<8){ set('New password must be at least 8 characters','error'); return; }
      try{
        const r = await fetch('/api/v1/account/password', { method:'POST', headers:{'Content-Type':'application/json','X-User-Key': key }, body: JSON.stringify({ current, next })});
        const j = await r.json().catch(()=>({}));
        if(r.ok){
          set('Password updated','success');
          document.getElementById('pwdCurrent').value='';
          document.getElementById('pwdNew').value='';
          const p=document.getElementById('pwdPanel'); if(p) p.style.display='none';
          const am = document.getElementById('accountMsg'); if (am){ am.textContent='Password updated'; am.style.color='#80ff80'; }
        }
        else { set((j && j.message)? j.message : 'Failed to update password','error'); }
      }catch(e){ set('Failed to update password','error'); }
    }
  </script>
  </head>
  <body>
    )HTML" +
               buildHeaderHtml() + R"HTML(
    <div class="wrap">
      <a href="/browser/marketplace" style="color:#4da3ff;text-decoration:none">← Back to Marketplace</a>
      <h1>👤 My Account</h1>
      <div id="signinPanel" class="panel">
        <h3>Sign In</h3>
        <div class="row">
          <label for="email" style="min-width:90px">📧 Email</label>
          <input id="email" placeholder="you@example.com" style="flex:1" />
        </div>
        <div class="row">
          <label for="password" style="min-width:90px">🔒 Password</label>
          <input id="password" type="password" placeholder="••••••••" style="flex:1" />
        </div>
        <div id="signinMsg" class="muted" style="margin:6px 0 10px 0"></div>
        <div class="row" style="gap:8px;justify-content:space-between;align-items:center">
          <div style="display:flex;gap:8px;align-items:center">
            <button onclick="signin()">Sign In</button>
            <button class="secondary" onclick="window.location.href='/browser/create-account'">Create Account</button>
          </div>
          <a href="#" class="muted" onclick="openReset(event)">Forgot password?</a>
        </div>
        <div id="resetPanel" class="panel" style="display:none;margin-top:10px">
          <h3>🔑 Reset Password</h3>
          <div class="row"><span>Please provide your email to reset your password</span></div>
          <div class="row"><label style="min-width:90px">Email</label><input id="resetEmail" placeholder="you@example.com" style="flex:1"/></div>
          <div id="resetMsg" class="muted" style="margin:6px 0 10px 0"></div>
          <div class="row" style="gap:8px"><button onclick="requestReset()">Reset Password</button><button class="secondary" onclick="closeReset()">Cancel</button></div>
        </div>
      </div>
      <div id="infoPanel" class="panel" style="display:none">
        <h3>👤 Account</h3>
        <div class="row"><strong style="min-width:90px">Username</strong> <span id="infoUsername"></span></div>
        <div class="row"><strong style="min-width:90px">Email</strong> <span id="infoEmail"></span></div>
        <div class="row" style="gap:8px">
          <button class="secondary" onclick="openChangePassword()">Change Password</button>
          <button onclick="signout()">Sign Out</button>
        </div>
        <div id="accountMsg" class="muted" style="margin:6px 0 10px 0"></div>
        <div id="pwdPanel" class="panel" style="display:none;margin-top:10px">
          <h3>🔑 Change Password</h3>
          <div class="row"><label style="min-width:140px">Current password</label><input id="pwdCurrent" type="password" placeholder="••••••••" style="flex:1"/></div>
          <div class="row"><label style="min-width:140px">New password</label><input id="pwdNew" type="password" placeholder="At least 8 characters" style="flex:1"/></div>
          <div id="pwdMsg" class="muted" style="margin:6px 0 10px 0"></div>
          <div class="row" style="gap:8px"><button onclick="changePassword()">Update</button><button class="secondary" onclick="document.getElementById('pwdPanel').style.display='none'">Cancel</button></div>
        </div>
        <div class="row"></div>
        <h3>⭐ My Ratings</h3>
        <table id="ratedTableWrap" style="width:100%;border-collapse:collapse">
          <thead><tr style="text-align:left;color:#9aa4b2"><th style="padding:6px 4px">Extension</th><th style="padding:6px 4px">Rating</th><th style="padding:6px 4px">Date</th><th style="padding:6px 4px"></th></tr></thead>
          <tbody id="ratedTable"></tbody>
        </table>
        <div id="ratedEmpty" class="muted" style="padding:8px 4px; display:none">No ratings yet</div>
        <h3>🛒 My Purchases</h3>
        <table id="purchasedTableWrap" style="width:100%;border-collapse:collapse">
          <thead><tr style="text-align:left;color:#9aa4b2"><th style="padding:6px 4px">Extension</th><th style="padding:6px 4px">Date</th></tr></thead>
          <tbody id="purchasedTable"></tbody>
        </table>
        <div id="purchasedEmpty" class="muted" style="padding:8px 4px; display:none">No purchases yet</div>
      </div>
      
      <div id="deletePanel" class="panel danger" style="display:none">
        <h3>🗑️ Delete Account</h3>
        <p>This removes your ratings and purchase records. This cannot be undone.</p>
        <div id="msg" class="muted" style="margin:6px 0 10px 0"></div>
        <button onclick="deleteAccount()">Delete Account</button>
      </div>
    </div>
    <script>
      (async function init(){
        const key = getUserKey();
        if (key){
          signedIn = true;
          const signPanel = document.getElementById('signinPanel'); if(signPanel) signPanel.style.display='none';
          const infoPanel = document.getElementById('infoPanel'); if(infoPanel) infoPanel.style.display='block';
          const del = document.getElementById('deletePanel'); if(del) del.style.display='block';
          try{
            const r = await fetch('/api/v1/account', { headers: { 'X-User-Key': key }});
            const j = await r.json();
            if (!r.ok){ setUserKey(''); signedIn=false; if(signPanel) signPanel.style.display='block'; if(infoPanel) infoPanel.style.display='none'; if(del) del.style.display='none'; return; }

            if (j && j.data){
              let d=j.data; if(typeof d==='string'){ try{ d=JSON.parse(d);}catch(e){} }
              document.getElementById('infoEmail').textContent = d.email||'';
              document.getElementById('infoUsername').textContent = d.username||'';
            }
          }catch(e){}
          await loadActivity();
        }
        await handleResetToken();
      })();
    </script>
    )HTML" +
               buildFooterHtml() + R"HTML(
  </body>
</html>)HTML";
    }

    String BrowserUiHandler::buildCreateAccountHtml() const
    {
        return R"HTML(<!DOCTYPE html>
<html lang="en">
<head>
  <meta charset="utf-8" />
  <meta name="viewport" content="width=device-width, initial-scale=1" />
  <title>👤 Create Account - Mosaic</title>
  <style>
    /* shared */
    )HTML" +
               buildSharedStyles() + R"HTML(
    /* page-specific */
    .wrap{max-width:700px;margin:0 auto;padding:20px}
    input,button{background:#0e1320;border:1px solid #2a3142;color:#e6e6e6;padding:10px;border-radius:6px}
    button{background:#4da3ff;color:#08111f;border:0;font-weight:700;cursor:pointer}
    .row{display:flex;gap:10px;align-items:center;margin:8px 0}
    .panel{background:#151922;border:1px solid #1e2432;border-radius:10px;padding:16px;margin-top:16px}
    .muted{color:#9aa4b2}
  </style>
  <script>
    )HTML" +
               buildUserMenuScript() + R"HTML(
    let creating=false; let token='';
    function setCookie(n,v,days){ try{ const d=new Date(); d.setTime(d.getTime()+((days||365)*24*60*60*1000)); document.cookie=n+'='+encodeURIComponent(v)+'; expires='+d.toUTCString()+'; path=/'; }catch(e){} }
    function getCookie(n){ try{ return document.cookie.split('; ').reduce((a,c)=>{ const [k,...r]=c.split('='); a[k]=decodeURIComponent(r.join('=')); return a; },{})[n]||''; }catch(e){ return ''; } }
    function delCookie(n){ try{ document.cookie=n+'=; expires=Thu, 01 Jan 1970 00:00:00 GMT; path=/'; }catch(e){} }
    function isValidUsername(u){ return /^[A-Za-z0-9_.-]{2,}$/.test(u); }
    function isValidEmail(e){ return /.+@.+\..+/.test(e); }
    function validate(){
      const u=document.getElementById('username').value.trim();
      const m=document.getElementById('email').value.trim();
      const p=document.getElementById('password').value;
      const btn=document.getElementById('createBtn');
      const warn=document.getElementById('warn');
      let msg='';
      if (u.length>0 && !isValidUsername(u)) msg='Username: 2+ chars; letters, digits, _, -, . only';
      else if (m.length>0 && !isValidEmail(m)) msg='Enter a valid email address';
      else if (p.length>0 && p.length<8) msg='Password must be at least 8 characters';
      warn.textContent = msg;
      btn.disabled = creating || !(isValidUsername(u) && isValidEmail(m) && p.length>=8);
    }
    async function createAccount(){
      creating=true; validate();
      const u=document.getElementById('username').value.trim();
      const m=document.getElementById('email').value.trim();
      const n=(document.getElementById('name')?document.getElementById('name').value.trim():'');
      const p=document.getElementById('password').value;
      const msg=document.getElementById('msg'); msg.textContent='Creating your account...';
      try{
        const r = await fetch('/api/v1/account/register', { method:'POST', headers:{'Content-Type':'application/json'}, body: JSON.stringify({username:u, name:n, email:m, password:p})});
        const j = await r.json();
        if (!r.ok){ msg.textContent = (j && j.message) ? j.message : 'Failed to create account'; creating=false; validate(); return; }
        let d=j.data; if(typeof d==='string'){ try{ d=JSON.parse(d);}catch(e){} }
        token = d && d.token ? d.token : '';
        if (!token){ msg.textContent='Failed to start verification'; creating=false; validate(); return; }
        msg.textContent='Verification email sent. Waiting for confirmation...';
        pollVerify();
      }catch(e){ msg.textContent='Failed to contact server'; creating=false; validate(); }
    }
    async function pollVerify(){
      try{
        const r = await fetch('/api/v1/account/verify/status?token='+encodeURIComponent(token));
        const j = await r.json();
        const ok = r.ok && j && j.data && j.data.verified===true;
        if (ok){
          document.getElementById('msg').textContent='Verification complete';
          const ff = document.getElementById('formFields'); if (ff) ff.style.display='none';
          document.getElementById('done').style.display='block';
          creating=false; validate(); return;
        }
      }catch(e){}
      setTimeout(pollVerify, 2000);
    }
    function gotoAccount(){ window.location.href='/browser/account'; }
    window.addEventListener('DOMContentLoaded', ()=>{
      ['username','name','email','password'].forEach(id=>{ const el=document.getElementById(id); if(el) el.addEventListener('input', validate); });
      validate();
    });
  </script>
</head>
<body>
  )HTML" + buildHeaderHtml() +
               R"HTML(
  <div class="wrap">
    <a href="/browser/marketplace" style="color:#4da3ff;text-decoration:none">← Back to Marketplace</a>
    <h1>👤 Create Account</h1>
    <div class="panel">
      <div id="formFields">
        <div class="row"><label style="min-width:110px">👤 Username</label><input id="username" placeholder="yourname" style="flex:1"/></div>
        <div class="row"><label style="min-width:110px">🪪 Name</label><input id="name" placeholder="Your name" style="flex:1"/></div>
        <div class="row"><label style="min-width:110px">✉️ Email</label><input id="email" placeholder="you@example.com" style="flex:1"/></div>
        <div class="row"><label style="min-width:110px">🔒 Password</label><input id="password" type="password" placeholder="••••••••" style="flex:1"/></div>
        <div id="warn" class="muted" style="margin:6px 0 10px 0"></div>
        <button id="createBtn" onclick="createAccount()">Create Account</button>
      </div>
      <div id="msg" class="muted" style="margin-top:10px"></div>
      <div id="done" style="display:none;margin-top:10px"><button onclick="gotoAccount()">Go to My Account</button></div>
    </div>
  </div>
  )HTML" + buildFooterHtml() +
               R"HTML(
</body>
</html>)HTML";
    }
}
