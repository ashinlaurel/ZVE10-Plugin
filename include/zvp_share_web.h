#ifndef ZVP_SHARE_WEB_H
#define ZVP_SHARE_WEB_H

/* Keep translations as adjacent literals: the page remains a static byte array. */
#if defined(ZVP_LANG_EN)
#define ZVP_SHARE_WEB_TEXT(zh, en) en
#else
#define ZVP_SHARE_WEB_TEXT(zh, en) zh
#endif

static const char g_zvp_share_index_html[] =
ZVP_SHARE_WEB_TEXT("<!DOCTYPE html><html lang='zh-CN'><head><meta charset='utf-8'>", "<!DOCTYPE html><html lang='en'><head><meta charset='utf-8'>")
"<meta name='viewport' content='width=device-width,initial-scale=1,maximum-scale=1'>"
ZVP_SHARE_WEB_TEXT("<title>Sony ZV-E10 无线快传</title>", "<title>Sony ZV-E10 Wireless Share</title>")
"<style>"
":root{--bg:#0d0e11;--card:#17191f;--bd:#272b36;--fg:#f2f4f8;--sub:#8f96a3;--ac:#ff6b2c;--ok:#22c55e;}"
"*{box-sizing:border-box;margin:0;padding:0;font-family:-apple-system,BlinkMacSystemFont,'Segoe UI',sans-serif;}"
"body{background:var(--bg);color:var(--fg);padding-bottom:76px;}"
"header{position:sticky;top:0;z-index:20;background:rgba(13,14,17,.92);backdrop-filter:blur(10px);border-bottom:1px solid var(--bd);padding:12px 14px;display:flex;align-items:center;justify-content:space-between;}"
".brand{font-size:16px;font-weight:700;letter-spacing:.3px;}.brand span{color:var(--ac);}"
".tabs{display:flex;gap:6px;}.tab{border:1px solid var(--bd);background:var(--card);color:var(--sub);padding:6px 12px;border-radius:16px;font-size:13px;cursor:pointer;}"
".tab.on{background:var(--fg);color:#000;border-color:var(--fg);font-weight:600;}"
".bar{display:flex;gap:8px;padding:10px 14px;flex-wrap:wrap;align-items:center;justify-content:space-between;}"
".subbar{display:flex;gap:8px;padding:0 14px 10px;flex-wrap:wrap;align-items:center;}"
".sel-in{padding:5px 10px;border-radius:14px;background:var(--card);border:1px solid var(--bd);color:var(--fg);font-size:12px;cursor:pointer;}"
".chips{display:flex;gap:6px;flex-wrap:wrap;}.chip{padding:5px 11px;border-radius:14px;background:var(--card);border:1px solid var(--bd);color:var(--sub);font-size:12px;cursor:pointer;}"
".chip.on{background:var(--ac);color:#fff;border-color:var(--ac);font-weight:600;}"
".btn{background:var(--card);border:1px solid var(--bd);color:var(--fg);padding:7px 13px;border-radius:8px;font-size:13px;cursor:pointer;text-decoration:none;display:inline-block;}"
".btn.pri{background:var(--ac);border-color:var(--ac);color:#fff;font-weight:600;}"
".dgrp-hd{display:flex;align-items:center;justify-content:space-between;padding:10px 14px 6px;font-size:13px;font-weight:700;color:var(--fg);}"
".dgrp-hd span{display:flex;align-items:center;gap:6px;}"
".dgrp-hd small{font-weight:400;color:var(--sub);font-size:11px;}"
".dgrp-sel{background:transparent;border:1px solid var(--bd);color:var(--sub);padding:2px 9px;border-radius:12px;font-size:11px;cursor:pointer;}"
".dgrp-sel:hover{border-color:var(--ac);color:var(--fg);}"
".grid{display:grid;grid-template-columns:repeat(auto-fill,minmax(145px,1fr));gap:10px;padding:0 14px 8px;}"
".item{background:var(--card);border:1px solid var(--bd);border-radius:10px;overflow:hidden;position:relative;}"
".item.sel{border-color:var(--ac);box-shadow:0 0 0 1px var(--ac);}"
".twrap{position:relative;width:100%;aspect-ratio:1/1;background:#1d2028;overflow:hidden;cursor:pointer;}"
".thumb{width:100%;height:100%;object-fit:cover;display:block;}"
".play{position:absolute;left:50%;top:50%;transform:translate(-50%,-50%);width:38px;height:38px;border-radius:50%;background:rgba(0,0,0,.62);border:2px solid rgba(255,255,255,.9);display:flex;align-items:center;justify-content:center;color:#fff;font-size:15px;padding-left:2px;pointer-events:none;}"
".meta{padding:7px 8px;display:flex;justify-content:space-between;align-items:center;font-size:11px;color:var(--sub);}"
".nm{color:var(--fg);font-weight:600;font-size:12px;overflow:hidden;text-overflow:ellipsis;white-space:nowrap;max-width:95px;}"
".chk{position:absolute;top:6px;right:6px;width:22px;height:22px;border-radius:50%;border:2px solid #fff;background:rgba(0,0,0,.45);display:flex;align-items:center;justify-content:center;font-size:12px;cursor:pointer;color:#fff;z-index:2;}"
".item.sel .chk,.fsrow.sel .chk{background:var(--ac);border-color:var(--ac);}"
".badge{position:absolute;top:6px;left:6px;padding:2px 6px;border-radius:5px;font-size:10px;font-weight:700;background:rgba(0,0,0,.68);color:#fff;text-transform:uppercase;z-index:2;pointer-events:none;}"
".dock{position:fixed;bottom:0;left:0;right:0;background:rgba(23,25,31,.96);border-top:1px solid var(--bd);padding:10px 14px;display:none;justify-content:space-between;align-items:center;z-index:25;}"
".dock.show{display:flex;}"
".panel{padding:14px;max-width:560px;margin:0 auto;display:none;}"
".panel.on{display:block;}"
".card{background:var(--card);border:1px solid var(--bd);border-radius:12px;padding:14px;margin-bottom:12px;}"
".card h3{font-size:14px;margin-bottom:10px;color:var(--fg);}"
".row{margin-bottom:10px;}.row label{display:block;font-size:12px;color:var(--sub);margin-bottom:4px;}"
".row input,.row select{width:100%;padding:9px 10px;border-radius:8px;border:1px solid var(--bd);background:#0f1116;color:var(--fg);font-size:14px;}"
".sw{display:flex;justify-content:space-between;align-items:center;padding:6px 0;font-size:13px;}"
".modal{position:fixed;inset:0;background:rgba(0,0,0,.92);z-index:50;display:none;flex-direction:column;align-items:center;justify-content:center;padding:16px;}"
".modal.on{display:flex;}.modal img,.modal video{max-width:100%;max-height:76vh;border-radius:6px;object-fit:contain;background:#000;}"
".star{position:absolute;right:4px;bottom:4px;width:34px;height:34px;display:flex;align-items:center;justify-content:center;font-size:20px;color:#fff;text-shadow:0 0 4px #000;cursor:pointer;z-index:2;}"
".mnav{position:absolute;top:42%;width:40px;height:56px;border:0;border-radius:8px;background:rgba(0,0,0,.45);color:#fff;font-size:28px;cursor:pointer;z-index:3;}"
".mview{width:100%;max-height:76vh;overflow:auto;-webkit-overflow-scrolling:touch;}.mview img{display:block;margin:0 auto;cursor:zoom-in;}"
".modal img.z{width:300%;max-width:none;max-height:none;cursor:zoom-out;}"
".mbar{margin-top:12px;display:flex;gap:10px;align-items:center;flex-wrap:wrap;justify-content:center;}"
".toast{position:fixed;top:62px;left:50%;transform:translateX(-50%);background:#232734;color:#fff;padding:8px 16px;border-radius:20px;font-size:13px;display:none;z-index:60;border:1px solid var(--bd);}"
".fsbar{display:flex;gap:8px;padding:0 14px 10px;align-items:center;flex-wrap:wrap;}"
".fspath{flex:1;min-width:140px;font-size:12px;color:var(--sub);background:var(--card);border:1px solid var(--bd);border-radius:8px;padding:6px 10px;overflow:hidden;text-overflow:ellipsis;white-space:nowrap;}"
".fslist{display:flex;flex-direction:column;gap:6px;padding:0 14px;}"
".fsrow{display:flex;align-items:center;gap:10px;background:var(--card);border:1px solid var(--bd);border-radius:10px;padding:8px 12px;cursor:pointer;}"
".fsrow.sel{border-color:var(--ac);box-shadow:0 0 0 1px var(--ac);}"
".fsic{width:48px;height:48px;border-radius:8px;background:#232734;display:flex;align-items:center;justify-content:center;font-size:11px;font-weight:700;color:var(--ac);flex-shrink:0;text-transform:uppercase;}"
".fsic.dir{color:#f5c542;}"
".fsth-wrap{position:relative;width:48px;height:48px;border-radius:8px;overflow:hidden;background:#1d2028;flex-shrink:0;}"
".fsth{width:100%;height:100%;object-fit:cover;display:block;}"
".fsth-play{position:absolute;left:50%;top:50%;transform:translate(-50%,-50%);width:20px;height:20px;border-radius:50%;background:rgba(0,0,0,.65);border:1.5px solid #fff;display:flex;align-items:center;justify-content:center;color:#fff;font-size:9px;padding-left:1px;pointer-events:none;}"
".fsinfo{flex:1;min-width:0;}"
".fsnm{font-size:13px;font-weight:600;color:var(--fg);overflow:hidden;text-overflow:ellipsis;white-space:nowrap;}"
".fssz{font-size:11px;color:var(--sub);margin-top:2px;}"
"</style></head><body>"
"<header><div class='brand'>ZV-E10 <span>Share</span></div>"
ZVP_SHARE_WEB_TEXT("<div class='tabs'><button class='tab on' id='t-gal' onclick='swTab(0)'>相册</button>", "<div class='tabs'><button class='tab on' id='t-gal' onclick='swTab(0)'>Gallery</button>")
ZVP_SHARE_WEB_TEXT("<button class='tab' id='t-cfg' onclick='swTab(1)'>配网 / FTP</button></div></header>", "<button class='tab' id='t-cfg' onclick='swTab(1)'>Wi-Fi Setup / FTP</button></div></header>")
"<div id='v-gal'>"
"<div class='bar'><div class='chips'>"
ZVP_SHARE_WEB_TEXT("<button class='chip on' onclick=\"setF('all',this)\" id='c-all'>全部</button>", "<button class='chip on' onclick=\"setF('all',this)\" id='c-all'>All</button>")
"<button class='chip' onclick=\"setF('jpg',this)\" id='c-jpg'>JPG</button>"
"<button class='chip' onclick=\"setF('arw',this)\" id='c-arw'>ARW</button>"
"<button class='chip' onclick=\"setF('mp4',this)\" id='c-mp4'>MP4</button>"
ZVP_SHARE_WEB_TEXT("<button class='chip' onclick=\"setF('fav',this)\" id='c-fav'>★ 收藏</button>", "<button class='chip' onclick=\"setF('fav',this)\" id='c-fav'>★ Favorites</button>")
ZVP_SHARE_WEB_TEXT("<button class='chip' onclick=\"openSdMode(this)\" id='c-sd'>SD 卡</button>", "<button class='chip' onclick=\"openSdMode(this)\" id='c-sd'>SD card</button>")
"</div><div style='display:flex;gap:6px;'>"
ZVP_SHARE_WEB_TEXT("<button class='btn' onclick='refreshCur()'>刷新</button>", "<button class='btn' onclick='refreshCur()'>Refresh</button>")
ZVP_SHARE_WEB_TEXT("<button class='btn' onclick='toggleAll()'>全选</button>", "<button class='btn' onclick='toggleAll()'>Select all</button>")
"</div></div>"
"<div id='v-grid-wrap'>"
"<div class='subbar'>"
ZVP_SHARE_WEB_TEXT("<select class='sel-in' id='date-sel' onchange='setDate(this.value)'><option value=''>全部日期</option></select>", "<select class='sel-in' id='date-sel' onchange='setDate(this.value)'><option value=''>All dates</option></select>")
ZVP_SHARE_WEB_TEXT("<button class='chip on' id='btn-grp' onclick='toggleGrp()'>按日期分组</button>", "<button class='chip on' id='btn-grp' onclick='toggleGrp()'>Group by date</button>")
"</div>"
"<div id='gal-body'></div>"
ZVP_SHARE_WEB_TEXT("<div style='text-align:center;padding:16px;'><button class='btn' id='btn-more' onclick='loadMore()' style='display:none'>加载更多</button></div>", "<div style='text-align:center;padding:16px;'><button class='btn' id='btn-more' onclick='loadMore()' style='display:none'>Load more</button></div>")
"</div>"
"<div id='v-fs' style='display:none;'>"
ZVP_SHARE_WEB_TEXT("<div class='fsbar'><button class='btn' id='fs-up' onclick='fsUp()'>上一级</button>", "<div class='fsbar'><button class='btn' id='fs-up' onclick='fsUp()'>Up one level</button>")
"<div class='chips' id='fs-drives'></div>"
"<div class='fspath' id='fs-path'>A:/</div></div>"
"<div class='fslist' id='fs-list'></div>"
"</div>"
"</div>"
"<div id='v-cfg' class='panel'>"
ZVP_SHARE_WEB_TEXT("<div class='card'><h3>Wi-Fi 模式与热点 / 路由器设置</h3>", "<div class='card'><h3>Wi-Fi mode, hotspot and router settings</h3>")
ZVP_SHARE_WEB_TEXT("<div class='row'><label>工作模式</label><select id='wifi_mode'><option value='0'>5G AP 相机自建热点</option><option value='1'>STA 接入外部路由器 (DHCP)</option></select></div>", "<div class='row'><label>Connection mode</label><select id='wifi_mode'><option value='0'>5G AP Camera hotspot</option><option value='1'>STA Join a router (DHCP)</option></select></div>")
ZVP_SHARE_WEB_TEXT("<div class='row'><label>AP 热点名称 (SSID)</label><input id='ap_ssid'></div>", "<div class='row'><label>AP Hotspot name (SSID)</label><input id='ap_ssid'></div>")
ZVP_SHARE_WEB_TEXT("<div class='row'><label>AP 热点密码 (至少8位)</label><input id='ap_pass'></div>", "<div class='row'><label>AP hotspot password (at least 8 characters)</label><input id='ap_pass'></div>")
ZVP_SHARE_WEB_TEXT("<div class='row'><label>AP 信道 (推荐 149 / 36 / 6)</label><select id='ap_channel'>", "<div class='row'><label>AP channel (recommended: 149 / 36 / 6)</label><select id='ap_channel'>")
ZVP_SHARE_WEB_TEXT("<option value='149'>Ch.149 (5GHz 推荐)</option><option value='153'>Ch.153 (5GHz)</option>", "<option value='149'>Ch.149 (5GHz recommended)</option><option value='153'>Ch.153 (5GHz)</option>")
"<option value='157'>Ch.157 (5GHz)</option><option value='161'>Ch.161 (5GHz)</option>"
"<option value='165'>Ch.165 (5GHz)</option><option value='36'>Ch.36 (5GHz)</option>"
"<option value='40'>Ch.40 (5GHz)</option><option value='44'>Ch.44 (5GHz)</option>"
"<option value='48'>Ch.48 (5GHz)</option><option value='6'>Ch.6 (2.4GHz)</option>"
"<option value='1'>Ch.1 (2.4GHz)</option><option value='11'>Ch.11 (2.4GHz)</option></select></div>"
ZVP_SHARE_WEB_TEXT("<div class='row'><label>外部路由器名称 (STA SSID)</label><input id='sta_ssid' placeholder='输入家中/影棚 Wi-Fi 名称'></div>", "<div class='row'><label>Router name (STA SSID)</label><input id='sta_ssid' placeholder='Enter home or studio Wi-Fi name'></div>")
ZVP_SHARE_WEB_TEXT("<div class='row'><label>外部路由器密码 (STA Password)</label><input id='sta_pass' type='password' placeholder='无密码留空'></div>", "<div class='row'><label>Router password (STA)</label><input id='sta_pass' type='password' placeholder='Leave blank for an open network'></div>")
"</div>"
ZVP_SHARE_WEB_TEXT("<div class='card'><h3>LocalSend & FTP 后台自动推图</h3>", "<div class='card'><h3>LocalSend & FTP background transfers</h3>")
ZVP_SHARE_WEB_TEXT("<div class='row'><label>LocalSend 设备别名</label><input id='localsend_alias'></div>", "<div class='row'><label>LocalSend device name</label><input id='localsend_alias'></div>")
ZVP_SHARE_WEB_TEXT("<div class='sw'><span>启用 LocalSend 局域网互传</span><input type='checkbox' id='localsend_enabled'></div>", "<div class='sw'><span>Enable LocalSend transfers</span><input type='checkbox' id='localsend_enabled'></div>")
ZVP_SHARE_WEB_TEXT("<div class='sw'><span>LocalSend HTTPS 安全传输</span><input type='checkbox' id='localsend_https'></div>", "<div class='sw'><span>LocalSend HTTPS transfers</span><input type='checkbox' id='localsend_https'></div>")
"<hr style='border:0;border-top:1px solid var(--bd);margin:10px 0;'>"
ZVP_SHARE_WEB_TEXT("<div class='sw'><span>启用 FTP/HTTP 推图</span><input type='checkbox' id='ftp_enabled'></div>", "<div class='sw'><span>Enable FTP/HTTP transfers</span><input type='checkbox' id='ftp_enabled'></div>")
ZVP_SHARE_WEB_TEXT("<div class='sw'><span>边拍边推 (新拍自动入队)</span><input type='checkbox' id='ftp_auto_push'></div>", "<div class='sw'><span>Automatically transfer new photos</span><input type='checkbox' id='ftp_auto_push'></div>")
ZVP_SHARE_WEB_TEXT("<div class='sw'><span>同时推送 ARW 原片</span><input type='checkbox' id='ftp_include_raw'></div>", "<div class='sw'><span>Include ARW originals</span><input type='checkbox' id='ftp_include_raw'></div>")
ZVP_SHARE_WEB_TEXT("<div class='row'><label>FTP / HTTP 服务器地址 (如 ftp://192.168.1.100:2121)</label>", "<div class='row'><label>FTP / HTTP server URL (e.g. ftp://192.168.1.100:2121)</label>")
"<div style='display:flex;gap:6px;'><input id='ftp_url' style='flex:1' placeholder='ftp://192.168.x.x:2121'>"
ZVP_SHARE_WEB_TEXT("<button class='btn' type='button' onclick='fillMyIp()'>填入本机IP</button></div></div>", "<button class='btn' type='button' onclick='fillMyIp()'>Use this device IP</button></div></div>")
ZVP_SHARE_WEB_TEXT("<div class='row'><label>账号</label><input id='ftp_user'></div>", "<div class='row'><label>Username</label><input id='ftp_user'></div>")
ZVP_SHARE_WEB_TEXT("<div class='row'><label>密码</label><input id='ftp_pass' type='password'></div>", "<div class='row'><label>Password</label><input id='ftp_pass' type='password'></div>")
ZVP_SHARE_WEB_TEXT("<div class='row'><label>远端存储目录</label><input id='ftp_remote_dir' placeholder='/DCIM'></div>", "<div class='row'><label>Destination folder</label><input id='ftp_remote_dir' placeholder='/DCIM'></div>")
ZVP_SHARE_WEB_TEXT("<div id='ftp-st' style='font-size:12px;color:var(--sub);margin:6px 0'>FTP 状态: 加载中...</div>", "<div id='ftp-st' style='font-size:12px;color:var(--sub);margin:6px 0'>FTP status: Loading...</div>")
ZVP_SHARE_WEB_TEXT("<button class='btn' style='width:100%;margin-top:4px' onclick='pushPending()'>立即推送未传照片到 FTP</button>", "<button class='btn' style='width:100%;margin-top:4px' onclick='pushPending()'>Send pending photos to  FTP</button>")
"</div>"
"<div style='display:flex;gap:10px;'>"
ZVP_SHARE_WEB_TEXT("<button class='btn pri' style='flex:1' onclick='saveCfg(false)'>仅保存至相机</button>", "<button class='btn pri' style='flex:1' onclick='saveCfg(false)'>Save to camera</button>")
ZVP_SHARE_WEB_TEXT("<button class='btn' style='flex:1;border-color:var(--ok);color:var(--ok)' onclick='saveCfg(true)'>保存并重启 Wi-Fi</button>", "<button class='btn' style='flex:1;border-color:var(--ok);color:var(--ok)' onclick='saveCfg(true)'>Save and restart Wi-Fi</button>")
"</div></div>"
ZVP_SHARE_WEB_TEXT("<div class='dock' id='dock'><span id='sel-cnt'>已选 0 项</span>", "<div class='dock' id='dock'><span id='sel-cnt'>Selected 0 items</span>")
ZVP_SHARE_WEB_TEXT("<div style='display:flex;gap:6px;'><button class='btn' onclick='clearSel()'>取消</button>", "<div style='display:flex;gap:6px;'><button class='btn' onclick='clearSel()'>Cancel</button>")
ZVP_SHARE_WEB_TEXT("<button class='btn' style='border-color:var(--ok);color:var(--ok)' onclick='pushSel()'>推到 FTP</button>", "<button class='btn' style='border-color:var(--ok);color:var(--ok)' onclick='pushSel()'>Send to  FTP</button>")
ZVP_SHARE_WEB_TEXT("<button class='btn pri' onclick='dlSel()'>下载</button></div></div>", "<button class='btn pri' onclick='dlSel()'>Download</button></div></div>")
"<div class='modal' id='mod' onclick='if(event.target===this)closeMod()'>"
ZVP_SHARE_WEB_TEXT("<div id='mod-ld' style='color:var(--sub);font-size:13px;padding:24px;'>正在加载预览...</div>", "<div id='mod-ld' style='color:var(--sub);font-size:13px;padding:24px;'>Loading preview...</div>")
"<button class='mnav' id='mod-prev' style='left:6px' onclick='navMod(-1)'>‹</button><button class='mnav' id='mod-next' style='right:6px' onclick='navMod(1)'>›</button>"
"<div class='mview' id='mod-w' onclick='if(event.target===this)closeMod()'><img id='mod-img' onclick='zoomMod(event)'></div><video id='mod-vid' controls playsinline preload='metadata' style='display:none'></video>"
"<div class='mbar'><span id='mod-name' style='font-size:13px;color:#ccc'></span>"
"<button class='btn' id='mod-fav' onclick='if(cur)togFav(cur)'></button><button class='btn' id='mod-sel' onclick='togCur()'></button>"
"<button class='btn' id='mod-hq' style='display:none'></button>"
ZVP_SHARE_WEB_TEXT("<a class='btn pri' id='mod-dl' download>下载原文件</a>", "<a class='btn pri' id='mod-dl' download>Download original</a>")
ZVP_SHARE_WEB_TEXT("<button class='btn' onclick='closeMod()'>关闭</button></div></div>", "<button class='btn' onclick='closeMod()'>Close</button></div></div>")
"<div class='toast' id='toast'></div>"
"<script>"
"var flt='all',dateFlt='',grpDate=1,off=0,items=[],galSel={},sdSel={},fltTotal=0,gen=Date.now(),sdMode=0,fsPath='A:/',fsParent='',fsFiles=[],lastGrpDate=null,lastGrid=null,pageSz=48,szOf={};"
"var cur=null,lmTok=0,lmBusy=0,favs={};try{favs=JSON.parse(localStorage.getItem('zvfav'))||{};}catch(e){}"
/* Favorites live in this browser. The size is part of the key: file numbers get reused. */
"function fKey(it){return it.path+'|'+(it.size||0);}"
"function togFav(it){var k=fKey(it);if(favs[k])delete favs[k];else favs[k]={path:it.path,name:it.name,kind:it.kind,size:it.size||0,date:it.date||''};"
ZVP_SHARE_WEB_TEXT("try{localStorage.setItem('zvfav',JSON.stringify(favs));}catch(e){toast('此浏览器无法保存收藏');}", "try{localStorage.setItem('zvfav',JSON.stringify(favs));}catch(e){toast('This browser cannot save favorites');}")
"document.querySelectorAll('.star').forEach(function(d){d.textContent=favs[d.dataset.k]?'★':'☆';});syncMod();}"
"function modList(){return sdMode?fsFiles.filter(function(f){return f.kind==='jpg'||f.kind==='arw'||f.kind==='mp4';}):items;}"
"function modIdx(L){for(var i=0;cur&&i<L.length;i++)if(L[i].path===cur.path)return i;return -1;}"
"function togCur(){if(!cur)return;var s=curSel();if(s[cur.path])delete s[cur.path];else s[cur.path]=1;renderSel();syncMod();}"
"function syncMod(){if(!cur)return;var L=modList(),i=modIdx(L),n=(sdMode||flt==='fav')?L.length:Math.max(fltTotal,L.length);"
"document.getElementById('mod-name').textContent=(i>=0?(i+1)+' / '+n+' · ':'')+cur.name+(cur.size?' ('+fmtSz(cur.size)+')':'');"
"document.getElementById('mod-prev').style.display=i>0?'block':'none';document.getElementById('mod-next').style.display=(i>=0&&i+1<L.length)?'block':'none';"
ZVP_SHARE_WEB_TEXT("document.getElementById('mod-fav').textContent=favs[fKey(cur)]?'★ 已收藏':'☆ 收藏';document.getElementById('mod-sel').textContent=curSel()[cur.path]?'✓ 已选':'选择';}", "document.getElementById('mod-fav').textContent=favs[fKey(cur)]?'★ Favorited':'☆ Favorite';document.getElementById('mod-sel').textContent=curSel()[cur.path]?'✓ Selected':'Select';}")
/* Fetch the next page shortly before the end, so swiping carries on past the loaded photos. */
"function navMod(d){var L=modList(),i=modIdx(L),t=i<0?null:L[i+d];if(!t)return;openMod(t.path,t.name,t.kind,t.size);if(!sdMode&&flt!=='fav'&&i+d+5>=L.length&&off<fltTotal)loadMore();}"
"function curSel(){return sdMode?sdSel:galSel;}"
"function toast(m){var t=document.getElementById('toast');t.textContent=m;t.style.display='block';setTimeout(function(){t.style.display='none';},2400);}"
"function fmtSz(b){if(b>1048576)return (b/1048576).toFixed(1)+'MB';if(b>1024)return (b/1024).toFixed(0)+'KB';return b+'B';}"
"function swTab(n){document.getElementById('v-gal').style.display=n?'none':'block';document.getElementById('v-cfg').className='panel'+(n?' on':'');document.getElementById('t-gal').className='tab'+(n?'':' on');document.getElementById('t-cfg').className='tab'+(n?' on':'');if(n){loadCfg();pollFtp();}}"
"function resetGal(){lmTok++;lmBusy=0;off=0;items=[];lastGrpDate=null;lastGrid=null;document.getElementById('gal-body').innerHTML='';}"
"function setF(f,el){sdMode=0;flt=f;dateFlt='';document.getElementById('date-sel').value='';gen=Date.now();document.querySelectorAll('#v-gal>.bar .chip').forEach(function(c){c.className='chip';});el.className='chip on';document.getElementById('v-grid-wrap').style.display='block';document.getElementById('v-fs').style.display='none';resetGal();renderSel();loadMore();}"
"function setDate(v){dateFlt=v||'';resetGal();loadMore();}"
"function toggleGrp(){grpDate=grpDate?0:1;var b=document.getElementById('btn-grp');b.className='chip'+(grpDate?' on':'');rerenderGal();}"
"function openSdMode(el){sdMode=1;document.querySelectorAll('#v-gal>.bar .chip').forEach(function(c){c.className='chip';});el.className='chip on';document.getElementById('v-grid-wrap').style.display='none';document.getElementById('v-fs').style.display='block';renderSel();loadFs(fsPath);}"
ZVP_SHARE_WEB_TEXT("function refreshCur(){if(sdMode){loadFs(fsPath);toast('目录已刷新');}else{rescan();}}", "function refreshCur(){if(sdMode){loadFs(fsPath);toast('Folder refreshed');}else{rescan();}}")
"function fsUp(){if(fsParent)loadFs(fsParent);}"
"function loadFs(p){fetch('/api/fs?path='+encodeURIComponent(p||'')+'&_='+Date.now(),{cache:'no-store'}).then(r=>r.json()).then(d=>{"
ZVP_SHARE_WEB_TEXT("if(!d.ok){toast(d.err||'读取目录失败');return;}", "if(!d.ok){toast(d.err||'Could not read folder');return;}")
"fsPath=d.path||'A:/';fsParent=d.parent||'';fsFiles=[];"
"document.getElementById('fs-path').textContent=fsPath;"
"document.getElementById('fs-up').disabled=!fsParent;"
"var dr=document.getElementById('fs-drives');dr.innerHTML='';"
"(d.drives||[]).forEach(function(dv){var b=document.createElement('button');b.className='chip'+(fsPath.indexOf(dv)===0?' on':'');b.textContent=dv;b.onclick=function(){loadFs(dv);};dr.appendChild(b);});"
"var ls=document.getElementById('fs-list');ls.innerHTML='';"
ZVP_SHARE_WEB_TEXT("if(!(d.items||[]).length){var em=document.createElement('div');em.style.cssText='color:var(--sub);font-size:13px;padding:24px;text-align:center;';em.textContent='此目录为空';ls.appendChild(em);return;}", "if(!(d.items||[]).length){var em=document.createElement('div');em.style.cssText='color:var(--sub);font-size:13px;padding:24px;text-align:center;';em.textContent='This folder is empty';ls.appendChild(em);return;}")
"(d.items||[]).forEach(function(it){var row=document.createElement('div');row.className='fsrow'+(sdSel[it.path]?' sel':'');row.dataset.path=it.path;"
"if(!it.is_dir&&(it.kind==='jpg'||it.kind==='arw'||it.kind==='mp4')){"
"var tw=document.createElement('div');tw.className='fsth-wrap';"
"var im=document.createElement('img');im.className='fsth';im.loading='lazy';im.src='/api/thumb?path='+encodeURIComponent(it.path)+'&v='+(it.size||0)+'_'+gen;tw.appendChild(im);"
"if(it.kind==='mp4'){var pl=document.createElement('div');pl.className='fsth-play';pl.textContent='▶';tw.appendChild(pl);}"
"row.appendChild(tw);"
"}else{var ic=document.createElement('div');ic.className='fsic'+(it.is_dir?' dir':'');ic.textContent=it.is_dir?'DIR':(it.kind==='file'?'FILE':it.kind);row.appendChild(ic);}"
"var info=document.createElement('div');info.className='fsinfo';"
"var nm=document.createElement('div');nm.className='fsnm';nm.textContent=it.name;info.appendChild(nm);"
ZVP_SHARE_WEB_TEXT("var sz=document.createElement('div');sz.className='fssz';sz.textContent=it.is_dir?'文件夹':(it.kind.toUpperCase()+' · '+fmtSz(it.size||0));info.appendChild(sz);row.appendChild(info);", "var sz=document.createElement('div');sz.className='fssz';sz.textContent=it.is_dir?'Folder':(it.kind.toUpperCase()+' · '+fmtSz(it.size||0));info.appendChild(sz);row.appendChild(info);")
"if(it.is_dir){row.onclick=function(){loadFs(it.path);};var ar=document.createElement('span');ar.style.color='var(--sub)';ar.textContent='>';row.appendChild(ar);}"
"else{fsFiles.push(it);szOf[it.path]=it.size||0;row.onclick=function(){if(it.kind==='jpg'||it.kind==='arw'||it.kind==='mp4'){openMod(it.path,it.name,it.kind,it.size);}else{if(sdSel[it.path])delete sdSel[it.path];else sdSel[it.path]=1;renderSel();}};"
ZVP_SHARE_WEB_TEXT("var dl=document.createElement('a');dl.className='btn';dl.style.cssText='padding:5px 10px;font-size:12px;';dl.textContent='下载';dl.href='/api/file?dl=1&path='+encodeURIComponent(it.path);dl.download=it.name;dl.onclick=function(e){e.stopPropagation();};row.appendChild(dl);", "var dl=document.createElement('a');dl.className='btn';dl.style.cssText='padding:5px 10px;font-size:12px;';dl.textContent='Download';dl.href='/api/file?dl=1&path='+encodeURIComponent(it.path);dl.download=it.name;dl.onclick=function(e){e.stopPropagation();};row.appendChild(dl);")
"var cb=document.createElement('div');cb.className='chk';cb.style.position='static';cb.textContent='✓';cb.onclick=function(e){e.stopPropagation();if(sdSel[it.path])delete sdSel[it.path];else sdSel[it.path]=1;renderSel();};row.appendChild(cb);}"
ZVP_SHARE_WEB_TEXT("ls.appendChild(row);});}).catch(function(){toast('网络异常');});}", "ls.appendChild(row);});}).catch(function(){toast('Connection error');});}")
"function mkCard(it){szOf[it.path]=it.size||0;var div=document.createElement('div');div.className='item'+(galSel[it.path]?' sel':'');div.dataset.path=it.path;div.dataset.date=it.date||'';"
"var bd=document.createElement('span');bd.className='badge';bd.textContent=it.kind;div.appendChild(bd);"
"var ck=document.createElement('div');ck.className='chk';ck.textContent='✓';ck.onclick=function(e){e.stopPropagation();if(galSel[it.path])delete galSel[it.path];else galSel[it.path]=1;renderSel();};div.appendChild(ck);"
"var tw=document.createElement('div');tw.className='twrap';tw.onclick=function(){openMod(it.path,it.name,it.kind,it.size);};"
"var im=document.createElement('img');im.className='thumb';im.loading='lazy';im.src='/api/thumb?path='+encodeURIComponent(it.path)+'&v='+it.size+'_'+gen;tw.appendChild(im);"
"if(it.kind==='mp4'){var pl=document.createElement('div');pl.className='play';pl.textContent='▶';tw.appendChild(pl);}"
"var fs=document.createElement('div');fs.className='star';fs.dataset.k=fKey(it);fs.textContent=favs[fKey(it)]?'★':'☆';fs.onclick=function(e){e.stopPropagation();togFav(it);};tw.appendChild(fs);"
/* A favorite missing from this card is only hidden: it may be on another card. */
"if(flt==='fav')im.onerror=function(){im.onerror=null;fetch(im.src).then(function(q){if(q.status===404){div.remove();items=items.filter(function(x){return x.path!==it.path;});}}).catch(function(){});};"
"div.appendChild(tw);"
"var mt=document.createElement('div');mt.className='meta';"
"var nm=document.createElement('span');nm.className='nm';nm.textContent=it.name;mt.appendChild(nm);"
"var sz=document.createElement('span');sz.textContent=fmtSz(it.size);mt.appendChild(sz);div.appendChild(mt);return div;}"
"function appendCards(list){var body=document.getElementById('gal-body');"
"if(!grpDate){if(!lastGrid){lastGrid=document.createElement('div');lastGrid.className='grid';body.appendChild(lastGrid);}list.forEach(function(it){lastGrid.appendChild(mkCard(it));});return;}"
ZVP_SHARE_WEB_TEXT("list.forEach(function(it){var dk=it.date||'未知日期';", "list.forEach(function(it){var dk=it.date||'Unknown date';")
"if(dk!==lastGrpDate||!lastGrid){lastGrpDate=dk;var hd=document.createElement('div');hd.className='dgrp-hd';"
"var sp=document.createElement('span');sp.textContent=dk;hd.appendChild(sp);"
ZVP_SHARE_WEB_TEXT("var bt=document.createElement('button');bt.className='dgrp-sel';bt.textContent='选当天';bt.onclick=function(){selByDate(dk);};hd.appendChild(bt);", "var bt=document.createElement('button');bt.className='dgrp-sel';bt.textContent='Select this date';bt.onclick=function(){selByDate(dk);};hd.appendChild(bt);")
"body.appendChild(hd);lastGrid=document.createElement('div');lastGrid.className='grid';body.appendChild(lastGrid);}"
"lastGrid.appendChild(mkCard(it));});}"
"function rerenderGal(){lastGrpDate=null;lastGrid=null;document.getElementById('gal-body').innerHTML='';if(items.length)appendCards(items);}"
ZVP_SHARE_WEB_TEXT("function selByDate(dk){var sub=items.filter(function(it){return (it.date||'未知日期')===dk;});if(!sub.length)return;var allOn=sub.every(function(it){return !!galSel[it.path];});sub.forEach(function(it){if(allOn)delete galSel[it.path];else galSel[it.path]=1;});renderSel();}", "function selByDate(dk){var sub=items.filter(function(it){return (it.date||'Unknown date')===dk;});if(!sub.length)return;var allOn=sub.every(function(it){return !!galSel[it.path];});sub.forEach(function(it){if(allOn)delete galSel[it.path];else galSel[it.path]=1;});renderSel();}")
ZVP_SHARE_WEB_TEXT("function syncDateSel(dates){var sel=document.getElementById('date-sel');if(!sel)return;var prev=dateFlt;sel.innerHTML='<option value=\"\">全部日期</option>';(dates||[]).forEach(function(ds){var o=document.createElement('option');o.value=ds;o.textContent=ds;sel.appendChild(o);});sel.value=prev;}", "function syncDateSel(dates){var sel=document.getElementById('date-sel');if(!sel)return;var prev=dateFlt;sel.innerHTML='<option value=\"\">All dates</option>';(dates||[]).forEach(function(ds){var o=document.createElement('option');o.value=ds;o.textContent=ds;sel.appendChild(o);});sel.value=prev;}")
"function loadFav(){var a=Object.keys(favs).map(function(k){return favs[k];}),ds={};a.forEach(function(it){if(it.date)ds[it.date]=1;});syncDateSel(Object.keys(ds).sort().reverse());"
"items=a.filter(function(it){return !dateFlt||it.date===dateFlt;}).sort(function(x,y){var m=x.date+x.path,n=y.date+y.path;return m<n?1:(m>n?-1:0);});off=fltTotal=items.length;document.getElementById('btn-more').style.display='none';"
ZVP_SHARE_WEB_TEXT("if(items.length)appendCards(items);else document.getElementById('gal-body').innerHTML='<div style=\"color:var(--sub);font-size:13px;padding:32px;text-align:center;\">暂无收藏，点按照片上的 ☆ 即可收藏</div>';}", "if(items.length)appendCards(items);else document.getElementById('gal-body').innerHTML='<div style=\"color:var(--sub);font-size:13px;padding:32px;text-align:center;\">No favorites yet. Tap ☆ on a photo to add it.</div>';}")
"function loadMore(){if(flt==='fav'){loadFav();return;}if(lmBusy)return;lmBusy=1;var tok=lmTok;var url='/api/media?type='+flt+'&offset='+off+'&limit='+pageSz+(dateFlt?'&date='+encodeURIComponent(dateFlt):'')+'&_='+gen;"
"fetch(url,{cache:'no-store'}).then(r=>r.json()).then(d=>{if(tok!==lmTok)return;lmBusy=0;"
ZVP_SHARE_WEB_TEXT("document.getElementById('c-all').textContent='全部('+d.total+')';", "document.getElementById('c-all').textContent='All('+d.total+')';")
"document.getElementById('c-jpg').textContent='JPG('+d.jpg+')';"
"document.getElementById('c-arw').textContent='ARW('+d.arw+')';"
"document.getElementById('c-mp4').textContent='MP4('+d.mp4+')';"
"if(off===0)syncDateSel(d.dates);"
"fltTotal=(d.filtered!==undefined)?d.filtered:d.total;"
"var list=d.items||[];"
ZVP_SHARE_WEB_TEXT("if(off===0&&list.length===0){document.getElementById('gal-body').innerHTML='<div style=\"color:var(--sub);font-size:13px;padding:32px;text-align:center;\">当前分类暂无文件</div>';}", "if(off===0&&list.length===0){document.getElementById('gal-body').innerHTML='<div style=\"color:var(--sub);font-size:13px;padding:32px;text-align:center;\">No files in this category</div>';}")
"else if(list.length){list.forEach(function(it){items.push(it);});appendCards(list);}"
"off+=list.length;syncMod();"
"var bm=document.getElementById('btn-more');"
ZVP_SHARE_WEB_TEXT("if(off<fltTotal&&list.length>0){bm.style.display='inline-block';bm.textContent='加载更多 ('+off+' / '+fltTotal+')';}else{bm.style.display='none';}", "if(off<fltTotal&&list.length>0){bm.style.display='inline-block';bm.textContent='Load more ('+off+' / '+fltTotal+')';}else{bm.style.display='none';}")
ZVP_SHARE_WEB_TEXT("}).catch(function(){if(tok!==lmTok)return;lmBusy=0;toast('加载失败，请检查 Wi-Fi 连接');});}", "}).catch(function(){if(tok!==lmTok)return;lmBusy=0;toast('Loading failed. Check  Wi-Fi connection');});}")
ZVP_SHARE_WEB_TEXT("function renderSel(){var s=curSel(),c=Object.keys(s).length;document.querySelectorAll('.item').forEach(function(d){d.className='item'+(galSel[d.dataset.path]?' sel':'');});document.querySelectorAll('.fsrow').forEach(function(d){d.className='fsrow'+(sdSel[d.dataset.path]?' sel':'');});document.getElementById('sel-cnt').textContent='已选 '+c+' 项';document.getElementById('dock').className='dock'+(c?' show':'');}", "function renderSel(){var s=curSel(),c=Object.keys(s).length;document.querySelectorAll('.item').forEach(function(d){d.className='item'+(galSel[d.dataset.path]?' sel':'');});document.querySelectorAll('.fsrow').forEach(function(d){d.className='fsrow'+(sdSel[d.dataset.path]?' sel':'');});document.getElementById('sel-cnt').textContent='Selected  '+c+'  items';document.getElementById('dock').className='dock'+(c?' show':'');}")
"function clearSel(){if(sdMode)sdSel={};else galSel={};renderSel();}"
"function toggleAll(){var src=sdMode?fsFiles:items,s=curSel();if(Object.keys(s).length===src.length&&src.length>0){clearSel();return;}if(sdMode)sdSel={};else galSel={};s=curSel();src.forEach(function(it){s[it.path]=1;});renderSel();}"
"function dlUrl(u,n){var a=document.createElement('a');a.href=u;a.download=n||'';document.body.appendChild(a);a.click();document.body.removeChild(a);}"
/* One file downloads as is; several go into one ZIP (split at 2 GB or 500 files). */
"var zipBusy=0;function dlSel(){var ks=Object.keys(curSel());if(!ks.length||zipBusy)return;"
"var one=function(p){dlUrl('/api/file?dl=1&path='+encodeURIComponent(p),p.split('/').pop());};"
"if(ks.length===1){one(ks[0]);return;}"
"var gs=[],g=null,sum=0;ks.forEach(function(p){var z=szOf[p]||0;if(!g||g.length>=500||sum+z>2e9){g=[];gs.push(g);sum=0;}g.push(p);sum+=z;});"
"zipBusy=1;var id=Date.now(),gi=0;"
ZVP_SHARE_WEB_TEXT("var fail=function(){zipBusy=0;toast('打包失败，请重试');};", "var fail=function(){zipBusy=0;toast('Could not prepare the download. Try again');};")
ZVP_SHARE_WEB_TEXT("toast('正在打包 '+ks.length+' 个文件'+(gs.length>1?'（'+gs.length+' 个压缩包）':''));", "toast('Packing '+ks.length+' files into '+(gs.length>1?gs.length+' ZIPs':'one ZIP'));")
"var nextG=function(){if(gi>=gs.length){zipBusy=0;return;}var L=gs[gi],my=id+gi,i=0;gi++;"
"if(L.length===1){one(L[0]);setTimeout(nextG,1500);return;}"
"var post=function(){if(i>=L.length){dlUrl('/api/zip?id='+my);setTimeout(nextG,1500);return;}"
"var c=[],n=0;while(i<L.length&&(!c.length||n+encodeURIComponent(L[i]).length<1800)){n+=encodeURIComponent(L[i]).length+1;c.push(L[i++]);}"
"fetch('/api/zip_add?id='+my,{method:'POST',headers:{'Content-Type':'text/plain'},body:c.join('\\n')}).then(r=>r.json()).then(function(d){if(d.ok)post();else fail();}).catch(fail);};post();};nextG();}"
ZVP_SHARE_WEB_TEXT("function pushSel(){var ks=Object.keys(curSel());if(!ks.length)return;fetch('/api/ftp_push',{method:'POST',headers:{'Content-Type':'application/json'},body:JSON.stringify({paths:ks})}).then(r=>r.json()).then(res=>{if(!res.ok){toast(res.err||'请先在设置填写 FTP 地址');return;}toast('已加入 FTP 推送队列 ('+res.queued+' 项)');clearSel();});}", "function pushSel(){var ks=Object.keys(curSel());if(!ks.length)return;fetch('/api/ftp_push',{method:'POST',headers:{'Content-Type':'application/json'},body:JSON.stringify({paths:ks})}).then(r=>r.json()).then(res=>{if(!res.ok){toast(res.err||'Enter the FTP URL in settings first');return;}toast('Added to FTP queue ('+res.queued+'  items)');clearSel();});}")
ZVP_SHARE_WEB_TEXT("function pushPending(){fetch('/api/ftp_push',{method:'POST',body:'{}'}).then(r=>r.json()).then(res=>{if(!res.ok){toast(res.err||'请先保存 FTP 地址');return;}toast('已入队 '+res.queued+' 个文件，正在后台推送');pollFtp();});}", "function pushPending(){fetch('/api/ftp_push',{method:'POST',body:'{}'}).then(r=>r.json()).then(res=>{if(!res.ok){toast(res.err||'Save the FTP URL first');return;}toast('Queued  '+res.queued+'  files queued for background transfer');pollFtp();});}")
ZVP_SHARE_WEB_TEXT("var ftpTmr=null;function pollFtp(){fetch('/api/ftp_status').then(r=>r.json()).then(s=>{var el=document.getElementById('ftp-st');if(el){var sp=(s.kbps>0)?(' · '+s.kbps+'KB/s'):'';el.textContent='FTP: '+(s.status||'待命')+' | 成功:'+s.sent_ok+' 队列:'+s.queued+(s.uploading?' ('+s.pct+'%)':'')+sp;}if(!ftpTmr)ftpTmr=setInterval(function(){if(document.getElementById('v-cfg').className.indexOf('on')>=0)pollFtp();},1800);});}", "var ftpTmr=null;function pollFtp(){fetch('/api/ftp_status').then(r=>r.json()).then(s=>{var el=document.getElementById('ftp-st');if(el){var sp=(s.kbps>0)?(' · '+s.kbps+'KB/s'):'';el.textContent='FTP: '+(s.status||'Idle')+' | Sent:'+s.sent_ok+' Queued:'+s.queued+(s.uploading?' ('+s.pct+'%)':'')+sp;}if(!ftpTmr)ftpTmr=setInterval(function(){if(document.getElementById('v-cfg').className.indexOf('on')>=0)pollFtp();},1800);});}")
ZVP_SHARE_WEB_TEXT("function fillMyIp(){fetch('/api/myip').then(r=>r.json()).then(d=>{if(!d.ok||!d.ip){toast('无法识别当前设备 IP');return;}var el=document.getElementById('ftp_url');var cur=(el.value||'').trim();if(cur){var m=cur.match(/^([a-zA-Z]+:\\/\\/)?([^:\\/]+)(:\\d+)?(\\/.*)?$/);var proto=(m&&m[1])?m[1]:'ftp://';var port=(m&&m[3])?m[3]:':2121';var pth=(m&&m[4])?m[4]:'';el.value=proto+d.ip+port+pth;}else{el.value='ftp://'+d.ip+':2121';}toast('已填入当前设备 IP: '+d.ip);});}", "function fillMyIp(){fetch('/api/myip').then(r=>r.json()).then(d=>{if(!d.ok||!d.ip){toast('Could not determine this device IP');return;}var el=document.getElementById('ftp_url');var cur=(el.value||'').trim();if(cur){var m=cur.match(/^([a-zA-Z]+:\\/\\/)?([^:\\/]+)(:\\d+)?(\\/.*)?$/);var proto=(m&&m[1])?m[1]:'ftp://';var port=(m&&m[3])?m[3]:':2121';var pth=(m&&m[4])?m[4]:'';el.value=proto+d.ip+port+pth;}else{el.value='ftp://'+d.ip+':2121';}toast('Device IP filled in: '+d.ip);});}")
"function openMod(p,n,k,sz){var v='&v='+(sz||0)+'_'+gen;cur=modList().filter(function(x){return x.path===p;})[0]||{path:p,name:n,kind:k,size:sz};syncMod();"
ZVP_SHARE_WEB_TEXT("var dl=document.getElementById('mod-dl');dl.href='/api/file?dl=1&path='+encodeURIComponent(p);dl.download=n;dl.textContent=(k==='mp4')?'下载视频':'下载原图';", "var dl=document.getElementById('mod-dl');dl.href='/api/file?dl=1&path='+encodeURIComponent(p);dl.download=n;dl.textContent=(k==='mp4')?'Download video':'Download original';")
"var im=document.getElementById('mod-img'),vd=document.getElementById('mod-vid'),ld=document.getElementById('mod-ld'),hb=document.getElementById('mod-hq');im.onload=im.onerror=null;im.className='';hb.style.display='none';"
"if(k==='mp4'){ld.style.display='none';im.style.display='none';im.removeAttribute('src');vd.style.display='block';vd.poster='/api/thumb?preview=1&path='+encodeURIComponent(p)+v;vd.src='/api/file?path='+encodeURIComponent(p);}"
"else{vd.pause();vd.removeAttribute('src');vd.load();vd.style.display='none';im.style.display='none';ld.style.display='block';"
/* A JPG without an embedded preview only yields the 160px thumbnail: load the photo itself. */
"var std='/api/thumb?preview=1&path='+encodeURIComponent(p)+v,org='/api/file?path='+encodeURIComponent(p)+v,full=0,hq=0;"
"var big=function(){if(k!=='jpg'||full||hq)return false;full=1;im.src=org;return true;};"
"im.onload=function(){if(!hq&&im.naturalWidth<=320&&big())return;ld.style.display='none';im.style.display='block';hb.disabled=false;"
ZVP_SHARE_WEB_TEXT("hb.textContent=hq?'标准画质':'原图画质'+(sz?' ('+fmtSz(sz)+')':'');", "hb.textContent=hq?'Standard quality':'Full quality'+(sz?' ('+fmtSz(sz)+')':'');")
"hb.style.display=(k==='jpg'&&!full)?'inline-block':'none';};"
ZVP_SHARE_WEB_TEXT("im.onerror=function(){if(hq){hq=0;im.src=std;toast('原图加载失败');}else if(!big()){ld.style.display='none';toast('无法预览此文件');}};", "im.onerror=function(){if(hq){hq=0;im.src=std;toast('Could not load full quality');}else if(!big()){ld.style.display='none';toast('Could not load preview');}};")
ZVP_SHARE_WEB_TEXT("hb.onclick=function(){hq=hq?0:1;hb.disabled=true;hb.textContent='加载中...';im.src=hq?org:std;};", "hb.onclick=function(){hq=hq?0:1;hb.disabled=true;hb.textContent='Loading...';im.src=hq?org:std;};")
"im.src=std;}"
"document.getElementById('mod').className='modal on';}"
/* Tap to zoom in on the tapped spot, tap again to fit. */
"function zoomMod(e){var im=e.target,w=document.getElementById('mod-w'),r=im.getBoundingClientRect(),x=(e.clientX-r.left)/r.width,y=(e.clientY-r.top)/r.height;"
"im.className=im.className?'':'z';if(im.className){w.scrollLeft=x*im.offsetWidth-w.clientWidth/2;w.scrollTop=y*im.offsetHeight-w.clientHeight/2;}}"
"(function(){var m=document.getElementById('mod'),x=0,y=0,on=0;"
"m.addEventListener('touchstart',function(e){var z=window.visualViewport?visualViewport.scale:1;on=e.touches.length===1&&z<1.05&&!(e.target.tagName==='VIDEO'&&e.touches[0].clientY>e.target.getBoundingClientRect().bottom-70)&&!document.getElementById('mod-img').className;x=e.touches[0].clientX;y=e.touches[0].clientY;},{passive:true});"
"m.addEventListener('touchend',function(e){if(!on)return;on=0;var t=e.changedTouches[0],dx=t.clientX-x,dy=t.clientY-y;if(Math.abs(dx)>50&&Math.abs(dx)>1.5*Math.abs(dy))navMod(dx<0?1:-1);},{passive:true});"
"document.addEventListener('keydown',function(e){if(!cur)return;if(e.key==='ArrowLeft')navMod(-1);else if(e.key==='ArrowRight')navMod(1);else if(e.key==='Escape')closeMod();});})();"
"function closeMod(){cur=null;document.getElementById('mod').className='modal';var im=document.getElementById('mod-img');im.onload=im.onerror=null;im.removeAttribute('src');var vd=document.getElementById('mod-vid');vd.pause();vd.removeAttribute('src');vd.load();vd.style.display='none';}"
ZVP_SHARE_WEB_TEXT("function rescan(){toast('正在扫描 SD 卡...');fetch('/api/scan',{method:'POST',cache:'no-store'}).then(function(){gen=Date.now();resetGal();loadMore();toast('相册已刷新');});}", "function rescan(){toast('Scanning SD card...');fetch('/api/scan',{method:'POST',cache:'no-store'}).then(function(){gen=Date.now();resetGal();loadMore();toast('Gallery refreshed');});}")
"function loadCfg(){fetch('/api/config').then(r=>r.json()).then(c=>{"
"['wifi_mode','ap_ssid','ap_pass','ap_channel','sta_ssid','sta_pass','localsend_alias','ftp_url','ftp_user','ftp_pass','ftp_remote_dir'].forEach(function(k){var el=document.getElementById(k);if(el&&c[k]!==undefined)el.value=c[k];});"
"['localsend_enabled','localsend_https','ftp_enabled','ftp_auto_push','ftp_include_raw'].forEach(function(k){var el=document.getElementById(k);if(el)el.checked=!!c[k];});});}"
"function saveCfg(apply){var o={};"
"['ap_ssid','ap_pass','sta_ssid','sta_pass','localsend_alias','ftp_url','ftp_user','ftp_pass','ftp_remote_dir'].forEach(function(k){o[k]=document.getElementById(k).value;});"
"o.wifi_mode=+document.getElementById('wifi_mode').value;o.ap_channel=+document.getElementById('ap_channel').value;"
"['localsend_enabled','localsend_https','ftp_enabled','ftp_auto_push','ftp_include_raw'].forEach(function(k){o[k]=document.getElementById(k).checked?1:0;});"
"fetch('/api/config',{method:'POST',headers:{'Content-Type':'application/json'},body:JSON.stringify(o)}).then(r=>r.json()).then(res=>{"
ZVP_SHARE_WEB_TEXT("if(!res.ok){toast('保存失败');return;}if(!apply){toast('已保存到相机 /setting/zvc/share.ini');return;}", "if(!res.ok){toast('Could not save settings');return;}if(!apply){toast('Saved to camera  /setting/zvc/share.ini');return;}")
ZVP_SHARE_WEB_TEXT("toast('配置已保存，正在重启相机 Wi-Fi...');fetch('/api/apply_wifi',{method:'POST'});});}", "toast('Settings saved. Restarting camera Wi-Fi...');fetch('/api/apply_wifi',{method:'POST'});});}")
"loadMore();"
"</script></body></html>";

#undef ZVP_SHARE_WEB_TEXT

#endif /* ZVP_SHARE_WEB_H */
