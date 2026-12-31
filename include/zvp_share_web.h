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
"<meta name='viewport' content='width=device-width,initial-scale=1,viewport-fit=cover'><meta name='theme-color' content='#0d0e11'>"
ZVP_SHARE_WEB_TEXT("<title>Sony ZV-E10 无线快传</title>", "<title>Sony ZV-E10 Wireless Share</title>")
"<style>"
":root{color-scheme:dark;--bg:#0d0e11;--card:#17191f;--bd:#323846;--fg:#f2f4f8;--sub:#b4bac6;--ac:#ff6b2c;}"
"*{box-sizing:border-box;margin:0;padding:0;font-family:-apple-system,BlinkMacSystemFont,'Segoe UI',sans-serif;}"
"body{background:var(--bg);color:var(--fg);padding-bottom:calc(84px + env(safe-area-inset-bottom));-webkit-text-size-adjust:100%;}"
"button,input,select{font:inherit;}button,.btn{-webkit-tap-highlight-color:transparent;}:focus-visible{outline:3px solid #fff;outline-offset:2px;}::selection{background:#fff;color:#000;}"
".ic{width:20px;height:20px;fill:none;stroke:currentColor;stroke-width:2;stroke-linecap:round;stroke-linejoin:round;display:block;}"
"header{position:sticky;top:0;z-index:20;background:var(--bg);border-bottom:1px solid var(--bd);padding:12px 14px;display:flex;align-items:center;justify-content:space-between;}"
".brand{white-space:nowrap;font-size:16px;font-weight:700;letter-spacing:.3px;}.brand span{color:var(--ac);}"
".tabs{display:flex;gap:6px;}.tab{border:1px solid var(--bd);background:var(--card);color:var(--fg);padding:0 13px;min-height:38px;border-radius:19px;font-size:14px;cursor:pointer;}"
".tab.on{background:var(--fg);color:#000;border-color:var(--fg);font-weight:600;}"
".cam{display:flex;align-items:center;flex-wrap:wrap;gap:0 14px;padding:2px 14px;border-bottom:1px solid var(--bd);font-size:13px;font-variant-numeric:tabular-nums;}.cam[hidden],.cam [hidden]{display:none;}"
".cam>*{display:flex;align-items:center;gap:6px;flex:none;max-width:100%;min-height:40px;white-space:nowrap;}.cam .ic{width:18px;height:18px;flex:none;}"
".cam .low{margin:7px 0;min-height:26px;background:#fff;color:#000;font-weight:700;padding:3px 8px;border-radius:6px;}"
".cam button{flex:0 1 auto;min-width:0;margin-left:auto;padding:0;border:0;background:none;color:var(--fg);cursor:pointer;}.cam button b{overflow:hidden;text-overflow:ellipsis;font-weight:600;}"
".bar{padding:12px 0 10px;}"
"select{-webkit-appearance:none;appearance:none;background:var(--card) url(\"data:image/svg+xml,%3Csvg xmlns='http://www.w3.org/2000/svg' viewBox='0 0 24 24' fill='none' stroke='%23fff' stroke-width='2.5'%3E%3Cpath d='M6 9l6 6 6-6'/%3E%3C/svg%3E\") no-repeat right 10px center/16px;}"
".tools{display:flex;gap:8px;padding:0 14px 6px;flex-wrap:wrap;align-items:center;}.tools>i{flex:1;}"
"#v-day{display:flex;gap:8px;}.solo #v-day{display:none;}"
".tools .btn:not(.ico),.tools .chip{padding:0 12px;}.sel-in{width:122px;padding:0 28px 0 12px;min-height:40px;max-width:150px;border-radius:10px;border:1px solid var(--bd);color:var(--fg);font-size:14px;cursor:pointer;}"
".chips{display:flex;gap:8px;overflow-x:auto;scrollbar-width:none;}.bar .chips{padding:0 14px;}.chips::-webkit-scrollbar{display:none;}"
".chip{flex:none;min-height:40px;padding:0 14px;border-radius:20px;background:var(--card);border:1px solid var(--bd);color:var(--fg);font-size:14px;white-space:nowrap;cursor:pointer;}"
".chip small{opacity:.75;margin-left:5px;font-size:12px;}"
".chip.on{background:#fff;color:#000;border-color:#fff;font-weight:700;}"
".btn{background:var(--card);border:1px solid var(--bd);color:var(--fg);min-height:40px;padding:0 14px;border-radius:10px;font-size:14px;cursor:pointer;text-decoration:none;display:inline-flex;align-items:center;justify-content:center;text-align:center;}"
".btn:disabled{opacity:.45;cursor:default;}"
".btn.pri{background:#fff;border-color:#fff;color:#000;font-weight:700;}"
".btn.ico{width:40px;padding:0;}"
".dgrp-hd{display:flex;align-items:center;justify-content:space-between;padding:14px 14px 8px;font-size:15px;font-weight:700;color:var(--fg);}"
".dgrp-hd span{display:flex;align-items:center;gap:6px;}"
".dgrp-sel{background:none;border:0;color:var(--sub);min-height:40px;margin:-10px -8px -10px 0;padding:0 8px;font-size:13px;text-decoration:underline;text-underline-offset:3px;cursor:pointer;}"
".grid{display:grid;grid-template-columns:repeat(auto-fill,minmax(108px,1fr));gap:6px;padding:0 14px 6px;}"
"@media(min-width:700px){.grid{grid-template-columns:repeat(auto-fill,minmax(170px,1fr));gap:10px;}}"
".item{position:relative;border-radius:8px;overflow:hidden;background:var(--card);}"
".item.sel{box-shadow:0 0 0 3px #fff;}.item.sel .thumb{opacity:.6;}"
".twrap{position:relative;width:100%;aspect-ratio:1/1;background:#1d2028;overflow:hidden;cursor:pointer;}"
".thumb{width:100%;height:100%;object-fit:cover;display:block;}"
".play{position:absolute;left:50%;top:50%;transform:translate(-50%,-50%);width:38px;height:38px;border-radius:50%;background:rgba(0,0,0,.62);border:2px solid rgba(255,255,255,.9);display:flex;align-items:center;justify-content:center;color:#fff;font-size:15px;padding-left:2px;pointer-events:none;}"
".meta{padding:6px 7px 7px;display:flex;justify-content:space-between;gap:6px;font-size:12px;color:var(--sub);}@media(max-width:699px){.meta .sz{display:none;}}"
".nm{color:var(--fg);font-size:12px;overflow:hidden;text-overflow:ellipsis;white-space:nowrap;}"
".chk{position:absolute;top:0;right:0;width:44px;height:44px;border:0;background:none;display:flex;align-items:center;justify-content:center;cursor:pointer;color:transparent;z-index:2;flex:none;}"
".chk::before{content:'';position:absolute;width:24px;height:24px;border-radius:50%;border:2px solid #fff;background:rgba(0,0,0,.45);}.chk .ic{position:relative;width:16px;height:16px;stroke-width:3;}"
".item.sel .chk,.fsrow.sel .chk{color:#000;}.item.sel .chk::before,.fsrow.sel .chk::before{background:#fff;}"
".badge{position:absolute;top:6px;left:6px;padding:2px 6px;border-radius:5px;font-size:11px;font-weight:700;background:rgba(0,0,0,.75);color:#fff;text-transform:uppercase;z-index:2;pointer-events:none;}"
".dock{position:fixed;bottom:0;left:0;right:0;background:var(--card);border-top:1px solid var(--bd);padding:10px 14px calc(10px + env(safe-area-inset-bottom));gap:10px;font-size:14px;font-weight:600;display:none;justify-content:space-between;align-items:center;z-index:25;}"
".dock.show{display:flex;}.dock span{white-space:nowrap;}"
".panel{padding:14px 14px 0;max-width:560px;margin:0 auto;display:none;}"
".panel.on{display:block;}"
".card{padding:4px 0 18px;margin-bottom:18px;border-bottom:1px solid var(--bd);}"
".card h2{font-size:18px;margin-bottom:10px;}.card>p,.note{font-size:14px;line-height:1.45;color:var(--sub);margin-bottom:14px;}"
".row{margin-bottom:14px;}.row label{display:block;font-size:14px;color:var(--fg);margin-bottom:6px;}"
".row input,.row select{width:100%;min-width:0;min-height:46px;padding:0 12px;border-radius:10px;border:1px solid #4a5060;background-color:#17191f;color:var(--fg);font-size:16px;}.row select{padding-right:34px;text-overflow:ellipsis;}.row input::placeholder{color:#9aa1af;}"
".sw{display:flex;justify-content:space-between;align-items:center;gap:14px;min-height:48px;font-size:15px;cursor:pointer;}"
".sw input{-webkit-appearance:none;appearance:none;flex:none;position:relative;width:52px;height:30px;border-radius:15px;border:2px solid #7d8596;background:none;cursor:pointer;transition:background .15s;}"
".sw input::after{content:'';position:absolute;top:4px;left:4px;width:18px;height:18px;border-radius:50%;background:#b4bac6;transition:transform .15s;}"
".sw input:checked{background:#fff;border-color:#fff;}.sw input:checked::after{transform:translateX(22px);background:#000;}"
"@media(prefers-reduced-motion:reduce){.sw input,.sw input::after{transition:none;}}"
".off{display:none;}.acts{display:flex;gap:10px;}.acts .btn{flex:1;min-height:48px;}"
".modal{position:fixed;inset:0;background:#000;z-index:50;display:none;flex-direction:column;align-items:stretch;}"
".modal.on{display:flex;}.modal img,.modal video{max-width:100%;max-height:100%;object-fit:contain;}"
".mtop{display:flex;align-items:center;gap:10px;padding:calc(8px + env(safe-area-inset-top)) 8px 8px 14px;}.mtop div{flex:1;min-width:0;}"
".mtop b{display:block;font-size:15px;overflow:hidden;text-overflow:ellipsis;white-space:nowrap;}.mtop span{font-size:13px;color:var(--sub);}"
".mmid{flex:1;min-height:0;position:relative;display:flex;align-items:center;justify-content:center;}.mmid video{width:100%;height:100%;}"
".star{position:absolute;right:0;bottom:0;border:0;background:none;width:44px;height:44px;display:flex;align-items:center;justify-content:center;font-size:20px;color:#fff;text-shadow:0 0 4px #000;cursor:pointer;z-index:2;}"
".mnav{position:absolute;top:50%;margin-top:-28px;width:44px;height:56px;border:0;border-radius:10px;background:rgba(0,0,0,.6);color:#fff;align-items:center;justify-content:center;cursor:pointer;z-index:3;}"
".mview{width:100%;height:100%;overflow:auto;display:flex;}.mview img{margin:auto;cursor:zoom-in;}"
".modal img.z{width:300%;max-width:none;max-height:none;cursor:zoom-out;}"
".mbar{display:flex;gap:8px;padding:10px 14px calc(12px + env(safe-area-inset-bottom));width:100%;max-width:640px;margin:0 auto;}.mbar .btn{flex:1 1 0;min-width:0;min-height:50px;padding:4px;font-size:13px;line-height:1.25;}"
".toast{position:fixed;top:66px;left:50%;transform:translateX(-50%);width:max-content;max-width:calc(100vw - 28px);background:#fff;color:#000;padding:10px 16px;border-radius:10px;font-size:14px;font-weight:600;display:none;z-index:60;}"
".fsbar{display:flex;gap:8px;padding:6px 14px 12px;align-items:center;flex-wrap:wrap;}"
".fspath{flex:1;min-width:140px;font-size:14px;color:var(--sub);overflow:hidden;text-overflow:ellipsis;white-space:nowrap;}"
".fslist{display:flex;flex-direction:column;padding:0 14px;}"
".fsrow{display:flex;align-items:center;gap:10px;border-top:1px solid var(--bd);padding:10px 0;cursor:pointer;}"
".fsrow.sel{background:#232734;box-shadow:0 0 0 8px #232734;border-radius:2px;}"
".fsic{width:48px;height:48px;border-radius:8px;background:#232734;display:flex;align-items:center;justify-content:center;font-size:12px;font-weight:700;color:var(--fg);flex-shrink:0;text-transform:uppercase;}"
".fsth-wrap{position:relative;width:48px;height:48px;border-radius:8px;overflow:hidden;background:#1d2028;flex-shrink:0;}"
".fsth{width:100%;height:100%;object-fit:cover;display:block;}"
".fsth-play{position:absolute;left:50%;top:50%;transform:translate(-50%,-50%);width:20px;height:20px;border-radius:50%;background:rgba(0,0,0,.65);border:1.5px solid #fff;display:flex;align-items:center;justify-content:center;color:#fff;font-size:9px;padding-left:1px;pointer-events:none;}"
".fsinfo{flex:1;min-width:0;}"
".fsnm{font-size:15px;font-weight:600;color:var(--fg);overflow:hidden;text-overflow:ellipsis;white-space:nowrap;}"
".fssz{font-size:13px;color:var(--sub);margin-top:2px;}"
"@media(max-width:350px){.brand span{display:none;}}"
"</style></head><body>"
"<header><div class='brand'>ZV-E10 <span>Share</span></div>"
ZVP_SHARE_WEB_TEXT("<div class='tabs'><button class='tab on' id='t-gal' onclick='swTab(0)'>相册</button>", "<div class='tabs'><button class='tab on' id='t-gal' onclick='swTab(0)'>Gallery</button>")
#if ZVP_FEAT_LUT
ZVP_SHARE_WEB_TEXT("<button class='tab' id='t-look' onclick='swTab(2)'>滤镜</button>", "<button class='tab' id='t-look' onclick='swTab(2)'>Filters</button>")
#endif
ZVP_SHARE_WEB_TEXT("<button class='tab' id='t-cfg' onclick='swTab(1)'>配网 / FTP</button></div></header>", "<button class='tab' id='t-cfg' onclick='swTab(1)'>Setup</button></div></header>")
#if ZVP_FEAT_LUT
ZVP_SHARE_WEB_TEXT("<div class='cam' id='cam' role='group' aria-label='相机状态' hidden>", "<div class='cam' id='cam' role='group' aria-label='Camera status' hidden>")
"<span id='cam-r'></span>"
"<span id='cam-b'><svg class='ic' viewBox='0 0 24 24' aria-hidden='true'><path d='M3 7h15v10H3zM21 10.5v3'/><path id='cam-l' stroke='none' fill='currentColor' d=''/></svg><span id='cam-bt'></span></span>"
"<span id='cam-c'><svg class='ic' viewBox='0 0 24 24' aria-hidden='true'><path d='M6 3h8l4 4v14H6zM9.5 6.5v3M13 6.5v3'/></svg><span id='cam-ct'></span></span>"
"<button id='cam-f' onclick='swTab(2)'><svg class='ic' viewBox='0 0 24 24' aria-hidden='true'><circle cx='9' cy='12' r='6'/><circle cx='15' cy='12' r='6'/></svg><b id='cam-ft'></b></button></div>"
#endif
"<div id='v-gal'>"
"<div class='bar'><div class='chips'>"
ZVP_SHARE_WEB_TEXT("<button class='chip on' onclick=\"setF('all',this)\" id='c-all'>全部</button>", "<button class='chip on' onclick=\"setF('all',this)\" id='c-all'>All</button>")
"<button class='chip' onclick=\"setF('jpg',this)\" id='c-jpg'>JPG</button>"
"<button class='chip' onclick=\"setF('arw',this)\" id='c-arw'>ARW</button>"
"<button class='chip' onclick=\"setF('mp4',this)\" id='c-mp4'>MP4</button>"
ZVP_SHARE_WEB_TEXT("<button class='chip' onclick=\"setF('fav',this)\" id='c-fav'>★ 收藏</button>", "<button class='chip' onclick=\"setF('fav',this)\" id='c-fav'>★ Favourites</button>")
ZVP_SHARE_WEB_TEXT("<button class='chip' onclick=\"openSdMode(this)\" id='c-sd'>SD 卡</button>", "<button class='chip' onclick=\"openSdMode(this)\" id='c-sd'>SD card</button>")
"</div></div>"
"<div class='tools' id='tools'><div id='v-day'>"
ZVP_SHARE_WEB_TEXT("<select class='sel-in' id='date-sel' aria-label='Date' onchange='setDate(this.value)'><option value=''>全部日期</option></select>", "<select class='sel-in' id='date-sel' aria-label='Date' onchange='setDate(this.value)'><option value=''>All days</option></select>")
ZVP_SHARE_WEB_TEXT("<button class='chip on' id='btn-grp' onclick='toggleGrp()'>按日期分组</button></div><i></i>", "<button class='chip on' id='btn-grp' onclick='toggleGrp()'>By day</button></div><i></i>")
ZVP_SHARE_WEB_TEXT("<button class='btn' onclick='toggleAll()'>全选</button><button class='btn ico' aria-label='刷新' onclick='refreshCur()'><svg class='ic' viewBox='0 0 24 24' aria-hidden='true'><path d='M20 11a8 8 0 1 0-2.3 6.3M20 5v6h-6'/></svg></button></div>", "<button class='btn' onclick='toggleAll()'>Select all</button><button class='btn ico' aria-label='Refresh' onclick='refreshCur()'><svg class='ic' viewBox='0 0 24 24' aria-hidden='true'><path d='M20 11a8 8 0 1 0-2.3 6.3M20 5v6h-6'/></svg></button></div>")
"<div id='v-grid-wrap'>"
"<div id='gal-body'></div>"
ZVP_SHARE_WEB_TEXT("<div style='text-align:center;padding:16px;'><button class='btn' id='btn-more' onclick='loadMore()' style='display:none'>加载更多</button></div>", "<div style='text-align:center;padding:16px;'><button class='btn' id='btn-more' onclick='loadMore()' style='display:none'>Load more</button></div>")
"</div>"
"<div id='v-fs' style='display:none;'>"
ZVP_SHARE_WEB_TEXT("<div class='fsbar'><button class='btn' id='fs-up' onclick='fsUp()'>上一级</button>", "<div class='fsbar'><button class='btn' id='fs-up' onclick='fsUp()'>Back</button>")
"<div class='chips' id='fs-drives'></div>"
"<div class='fspath' id='fs-path'>A:/</div></div>"
"<div class='fslist' id='fs-list'></div>"
"</div>"
"</div>"
"<div id='lk' style='display:none'></div>"
"<div id='v-cfg' class='panel'>"
ZVP_SHARE_WEB_TEXT("<div class='card'><h2>下载</h2>", "<div class='card'><h2>Downloads</h2>")
ZVP_SHARE_WEB_TEXT("<label class='sw'><span>多张照片打包为 ZIP</span><input type='checkbox' id='dl-zip' onchange='setZip(this.checked)'></label>", "<label class='sw'><span>Pack several photos into one ZIP</span><input type='checkbox' id='dl-zip' onchange='setZip(this.checked)'></label>")
"<p class='note' id='dl-note'></p></div>"
ZVP_SHARE_WEB_TEXT("<div class='card'><h2>Wi-Fi</h2>", "<div class='card'><h2>Wi-Fi</h2>")
ZVP_SHARE_WEB_TEXT("<div class='row'><label for='wifi_mode'>连接方式</label><select id='wifi_mode' onchange='cfgVis()'><option value='0'>相机自建热点</option><option value='1'>接入家中 / 影棚路由器</option></select></div>", "<div class='row'><label for='wifi_mode'>How to connect</label><select id='wifi_mode' onchange='cfgVis()'><option value='0'>Camera makes its own Wi-Fi</option><option value='1'>Camera joins your home Wi-Fi</option></select></div>")
"<div id='cfg-ap'>"
ZVP_SHARE_WEB_TEXT("<div class='row'><label for='ap_ssid'>相机 Wi-Fi 名称</label><input id='ap_ssid' autocapitalize='off' autocomplete='off'></div>", "<div class='row'><label for='ap_ssid'>Camera Wi-Fi name</label><input id='ap_ssid' autocapitalize='off' autocomplete='off'></div>")
ZVP_SHARE_WEB_TEXT("<div class='row'><label for='ap_pass'>相机 Wi-Fi 密码 (至少 8 位)</label><input id='ap_pass' autocapitalize='off' autocomplete='off'></div>", "<div class='row'><label for='ap_pass'>Camera Wi-Fi password (at least 8 characters)</label><input id='ap_pass' autocapitalize='off' autocomplete='off'></div>")
ZVP_SHARE_WEB_TEXT("<div class='row'><label for='ap_channel'>信道 (连接不稳时再更换)</label><select id='ap_channel'><option value='149'>5 GHz · 149 (推荐)</option><option value='153'>5 GHz · 153</option><option value='157'>5 GHz · 157</option><option value='161'>5 GHz · 161</option><option value='165'>5 GHz · 165</option><option value='36'>5 GHz · 36</option><option value='40'>5 GHz · 40</option><option value='44'>5 GHz · 44</option><option value='48'>5 GHz · 48</option><option value='6'>2.4 GHz · 6</option><option value='1'>2.4 GHz · 1</option><option value='11'>2.4 GHz · 11</option></select></div>", "<div class='row'><label for='ap_channel'>Channel (only change this if the connection is poor)</label><select id='ap_channel'><option value='149'>5 GHz · 149 (recommended)</option><option value='153'>5 GHz · 153</option><option value='157'>5 GHz · 157</option><option value='161'>5 GHz · 161</option><option value='165'>5 GHz · 165</option><option value='36'>5 GHz · 36</option><option value='40'>5 GHz · 40</option><option value='44'>5 GHz · 44</option><option value='48'>5 GHz · 48</option><option value='6'>2.4 GHz · 6</option><option value='1'>2.4 GHz · 1</option><option value='11'>2.4 GHz · 11</option></select></div>")
"</div><div id='cfg-sta'>"
ZVP_SHARE_WEB_TEXT("<div class='row'><label for='sta_ssid'>家中 Wi-Fi 名称</label><input id='sta_ssid' autocapitalize='off' autocomplete='off' placeholder='与路由器上的名称完全一致'></div>", "<div class='row'><label for='sta_ssid'>Home Wi-Fi name</label><input id='sta_ssid' autocapitalize='off' autocomplete='off' placeholder='Exactly as your phone shows it'></div>")
ZVP_SHARE_WEB_TEXT("<div class='row'><label for='sta_pass'>家中 Wi-Fi 密码</label><input id='sta_pass' type='password' placeholder='无密码留空'></div>", "<div class='row'><label for='sta_pass'>Home Wi-Fi password</label><input id='sta_pass' type='password' placeholder='Leave empty if there is none'></div>")
"</div></div>"
ZVP_SHARE_WEB_TEXT("<div class='card'><h2>LocalSend</h2><p>把照片发送到装有免费 LocalSend 应用的手机或电脑。</p>", "<div class='card'><h2>LocalSend</h2><p>Sends photos to phones and computers that have the free LocalSend app.</p>")
ZVP_SHARE_WEB_TEXT("<label class='sw'><span>启用 LocalSend</span><input type='checkbox' id='localsend_enabled' onchange='cfgVis()'></label>", "<label class='sw'><span>Use LocalSend</span><input type='checkbox' id='localsend_enabled' onchange='cfgVis()'></label>")
"<div id='cfg-ls'>"
ZVP_SHARE_WEB_TEXT("<div class='row'><label for='localsend_alias'>相机显示的名称</label><input id='localsend_alias'></div>", "<div class='row'><label for='localsend_alias'>Name shown for this camera</label><input id='localsend_alias'></div>")
ZVP_SHARE_WEB_TEXT("<label class='sw'><span>加密传输 (HTTPS)</span><input type='checkbox' id='localsend_https'></label>", "<label class='sw'><span>Encrypted transfers (HTTPS)</span><input type='checkbox' id='localsend_https'></label>")
"</div></div>"
ZVP_SHARE_WEB_TEXT("<div class='card'><h2>FTP 上传</h2><p>把照片复制到你的电脑、NAS 或服务器。</p>", "<div class='card'><h2>Upload to a server</h2><p>Copies photos to your own computer, NAS or server over FTP or HTTP.</p>")
ZVP_SHARE_WEB_TEXT("<label class='sw'><span>启用上传</span><input type='checkbox' id='ftp_enabled' onchange='cfgVis()'></label>", "<label class='sw'><span>Use uploads</span><input type='checkbox' id='ftp_enabled' onchange='cfgVis()'></label>")
"<div id='cfg-ftp'>"
ZVP_SHARE_WEB_TEXT("<label class='sw'><span>边拍边传</span><input type='checkbox' id='ftp_auto_push'></label>", "<label class='sw'><span>Upload new photos as you shoot</span><input type='checkbox' id='ftp_auto_push'></label>")
ZVP_SHARE_WEB_TEXT("<label class='sw'><span>同时上传 ARW 原片</span><input type='checkbox' id='ftp_include_raw'></label>", "<label class='sw'><span>Include RAW files (ARW)</span><input type='checkbox' id='ftp_include_raw'></label>")
ZVP_SHARE_WEB_TEXT("<div class='row'><label for='ftp_url'>服务器地址</label><div style='display:flex;gap:8px;'><input id='ftp_url' style='flex:1' autocapitalize='off' autocomplete='off' placeholder='ftp://192.168.x.x:2121'><button class='btn' type='button' onclick='fillMyIp()'>填入本机</button></div></div>", "<div class='row'><label for='ftp_url'>Server address</label><div style='display:flex;gap:8px;'><input id='ftp_url' style='flex:1' autocapitalize='off' autocomplete='off' placeholder='ftp://192.168.x.x:2121'><button class='btn' type='button' onclick='fillMyIp()'>This device</button></div></div>")
ZVP_SHARE_WEB_TEXT("<div class='row'><label for='ftp_user'>账号</label><input id='ftp_user' autocapitalize='off' autocomplete='off'></div>", "<div class='row'><label for='ftp_user'>Username</label><input id='ftp_user' autocapitalize='off' autocomplete='off'></div>")
ZVP_SHARE_WEB_TEXT("<div class='row'><label for='ftp_pass'>密码</label><input id='ftp_pass' type='password'></div>", "<div class='row'><label for='ftp_pass'>Password</label><input id='ftp_pass' type='password'></div>")
ZVP_SHARE_WEB_TEXT("<div class='row'><label for='ftp_remote_dir'>存储目录</label><input id='ftp_remote_dir' autocapitalize='off' placeholder='/DCIM'></div>", "<div class='row'><label for='ftp_remote_dir'>Folder on the server</label><input id='ftp_remote_dir' autocapitalize='off' placeholder='/DCIM'></div>")
ZVP_SHARE_WEB_TEXT("<p class='note' id='ftp-st'>正在读取状态...</p>", "<p class='note' id='ftp-st'>Checking upload status…</p>")
ZVP_SHARE_WEB_TEXT("<button class='btn' style='width:100%' onclick='pushPending()'>立即上传未传照片</button>", "<button class='btn' style='width:100%' onclick='pushPending()'>Upload waiting photos now</button>")
"</div></div>"
ZVP_SHARE_WEB_TEXT("<p class='note'>Wi-Fi 更改在重启 Wi-Fi 后生效，之后需要重新连接。</p>", "<p class='note'>Wi-Fi changes start after a Wi-Fi restart. You’ll need to connect again afterwards.</p>")
ZVP_SHARE_WEB_TEXT("<div class='acts'><button class='btn' onclick='saveCfg(true)'>保存并重启 Wi-Fi</button><button class='btn pri' onclick='saveCfg(false)'>保存</button></div></div>", "<div class='acts'><button class='btn' onclick='saveCfg(true)'>Save and restart Wi-Fi</button><button class='btn pri' onclick='saveCfg(false)'>Save</button></div></div>")
ZVP_SHARE_WEB_TEXT("<div class='dock' id='dock'><span id='sel-cnt'>已选 0 项</span>", "<div class='dock' id='dock'><span id='sel-cnt'>0 selected</span>")
ZVP_SHARE_WEB_TEXT("<div style='display:flex;gap:6px;'><button class='btn' onclick='clearSel()'>取消</button>", "<div style='display:flex;gap:6px;'><button class='btn' onclick='clearSel()'>Clear</button>")
ZVP_SHARE_WEB_TEXT("<button class='btn' id='dock-ftp' onclick='pushSel()'>上传</button>", "<button class='btn' id='dock-ftp' onclick='pushSel()'>Upload</button>")
ZVP_SHARE_WEB_TEXT("<button class='btn pri' id='dock-dl' onclick='dlSel()'>下载</button></div></div>", "<button class='btn pri' id='dock-dl' onclick='dlSel()'>Download</button></div></div>")
"<div class='modal' id='mod' onclick='if(event.target===this)closeMod()'>"
"<div class='mtop'><div><b id='mod-name'></b><span id='mod-pos'></span></div>"
ZVP_SHARE_WEB_TEXT("<button class='btn ico' aria-label='关闭' onclick='closeMod()'><svg class='ic' viewBox='0 0 24 24' aria-hidden='true'><path d='M6 6l12 12M18 6L6 18'/></svg></button></div>", "<button class='btn ico' aria-label='Close' onclick='closeMod()'><svg class='ic' viewBox='0 0 24 24' aria-hidden='true'><path d='M6 6l12 12M18 6L6 18'/></svg></button></div>")
"<div class='mmid'>"
ZVP_SHARE_WEB_TEXT("<div id='mod-ld' style='position:absolute;color:var(--sub);font-size:14px;'>正在加载预览...</div>", "<div id='mod-ld' style='position:absolute;color:var(--sub);font-size:14px;'>Loading preview…</div>")
ZVP_SHARE_WEB_TEXT("<button class='mnav' id='mod-prev' aria-label='上一张' style='left:8px' onclick='navMod(-1)'><svg class='ic' viewBox='0 0 24 24' aria-hidden='true'><path d='M15 5l-7 7 7 7'/></svg></button><button class='mnav' id='mod-next' aria-label='下一张' style='right:8px' onclick='navMod(1)'><svg class='ic' viewBox='0 0 24 24' aria-hidden='true'><path d='M9 5l7 7-7 7'/></svg></button>", "<button class='mnav' id='mod-prev' aria-label='Previous' style='left:8px' onclick='navMod(-1)'><svg class='ic' viewBox='0 0 24 24' aria-hidden='true'><path d='M15 5l-7 7 7 7'/></svg></button><button class='mnav' id='mod-next' aria-label='Next' style='right:8px' onclick='navMod(1)'><svg class='ic' viewBox='0 0 24 24' aria-hidden='true'><path d='M9 5l7 7-7 7'/></svg></button>")
"<div class='mview' id='mod-w' onclick='if(event.target===this)closeMod()'><img id='mod-img' alt='' onclick='zoomMod(event)'></div><video id='mod-vid' controls playsinline preload='metadata' style='display:none'></video></div>"
"<div class='mbar'><button class='btn' id='mod-fav' onclick='if(cur)togFav(cur)'></button><button class='btn' id='mod-sel' onclick='togCur()'></button>"
"<button class='btn' id='mod-hq' style='display:none'></button>"
ZVP_SHARE_WEB_TEXT("<a class='btn pri' id='mod-dl' download>下载</a></div></div>", "<a class='btn pri' id='mod-dl' download>Download</a></div></div>")
"<div class='toast' id='toast'></div>"
"<script>"
"var flt='all',dateFlt='',grpDate=1,off=0,items=[],galSel={},sdSel={},fltTotal=0,gen=Date.now(),sdMode=0,fsPath='A:/',fsParent='',fsFiles=[],lastGrpDate=null,lastGrid=null,pageSz=48,szOf={};"
"var cur=null,lmTok=0,lmBusy=0,favs={};try{favs=JSON.parse(localStorage.getItem('zvfav'))||{};}catch(e){}"
/* Favorites live in this browser. The size is part of the key: file numbers get reused. */
"function fKey(it){return it.path+'|'+(it.size||0);}"
"function togFav(it){var k=fKey(it);if(favs[k])delete favs[k];else favs[k]={path:it.path,name:it.name,kind:it.kind,size:it.size||0,date:it.date||''};"
ZVP_SHARE_WEB_TEXT("try{localStorage.setItem('zvfav',JSON.stringify(favs));}catch(e){toast('此浏览器无法保存收藏');}", "try{localStorage.setItem('zvfav',JSON.stringify(favs));}catch(e){toast('This browser can’t save favourites');}")
"document.querySelectorAll('.star').forEach(function(d){d.textContent=favs[d.dataset.k]?'★':'☆';});syncMod();}"
"function modList(){return sdMode?fsFiles.filter(function(f){return f.kind==='jpg'||f.kind==='arw'||f.kind==='mp4';}):items;}"
"function modIdx(L){for(var i=0;cur&&i<L.length;i++)if(L[i].path===cur.path)return i;return -1;}"
"function togCur(){if(!cur)return;var s=curSel();if(s[cur.path])delete s[cur.path];else s[cur.path]=1;renderSel();syncMod();}"
"function syncMod(){if(!cur)return;var L=modList(),i=modIdx(L),n=(sdMode||flt==='fav')?L.length:Math.max(fltTotal,L.length);"
"document.getElementById('mod-name').textContent=cur.name;document.getElementById('mod-pos').textContent=(i>=0?(i+1)+' / '+n:'')+(cur.size?(i>=0?' · ':'')+fmtSz(cur.size):'');"
"document.getElementById('mod-prev').style.display=i>0?'flex':'none';document.getElementById('mod-next').style.display=(i>=0&&i+1<L.length)?'flex':'none';"
ZVP_SHARE_WEB_TEXT("document.getElementById('mod-fav').textContent=favs[fKey(cur)]?'★ 已收藏':'☆ 收藏';document.getElementById('mod-sel').textContent=curSel()[cur.path]?'✓ 已选':'选择';}", "document.getElementById('mod-fav').textContent=favs[fKey(cur)]?'★ Favourite':'☆ Favourite';document.getElementById('mod-sel').textContent=curSel()[cur.path]?'✓ Selected':'Select';}")
/* Fetch the next page shortly before the end, so swiping carries on past the loaded photos. */
"function navMod(d){var L=modList(),i=modIdx(L),t=i<0?null:L[i+d];if(!t)return;openMod(t.path,t.name,t.kind,t.size);if(!sdMode&&flt!=='fav'&&i+d+5>=L.length&&off<fltTotal)loadMore();}"
"function curSel(){return sdMode?sdSel:galSel;}"
"function toast(m){var t=document.getElementById('toast');t.textContent=m;t.style.display='block';setTimeout(function(){t.style.display='none';},2400);}"
"function fmtSz(b){if(b>1048576)return (b/1048576).toFixed(1)+'MB';if(b>1024)return (b/1024).toFixed(0)+'KB';return b+'B';}"
"function swTab(n){['gal','cfg','look'].forEach(function(k,i){var b=document.getElementById('t-'+k);if(b)b.className='tab'+(i===n?' on':'');});"
"document.getElementById('v-gal').style.display=n===0?'block':'none';document.getElementById('v-cfg').className='panel'+(n===1?' on':'');document.getElementById('lk').style.display=n===2?'block':'none';"
"if(n===0)renderSel();else document.getElementById('dock').className='dock';"
"if(n===1){loadCfg();pollFtp();}if(n===2)looks();else if(window.ZvpLooks)ZvpLooks.hide();if(window.camTick){document.getElementById('cam-f').hidden=n===2;camTick();}}"
#if ZVP_FEAT_LUT
/* Status line. Words and shapes, never colour alone. */
"var camBusy=0,camBad=0,camTmr=null;function camSet(id,on,t,low){var e=document.getElementById(id);e.hidden=!on;e.className=low?'low':'';if(t!==null)document.getElementById(id==='cam-r'?id:id+'t').textContent=t;}"
"function camGb(m){return m>=10240?Math.floor(m/1024)+' GB':m>=1024?(Math.floor(m/102.4)/10).toFixed(1)+' GB':m+' MB';}"
"function camTick(){if(camBusy||document.hidden)return;camBusy=1;var c=new AbortController(),k=setTimeout(function(){c.abort();},8000);"
"fetch('/api/camera',{signal:c.signal}).then(function(r){if(r.status===404){clearInterval(camTmr);return null;}camBad=0;return r.ok?r.json():null;}).then(function(s){if(s)camShow(s);}).catch(function(){if(++camBad>1)camLost();}).then(function(){clearTimeout(k);camBusy=0;});}"
"function camShow(s){document.getElementById('cam').hidden=false;document.getElementById('cam-f').hidden=document.getElementById('lk').style.display!=='none';"
ZVP_SHARE_WEB_TEXT("camSet('cam-r',s.rec,'● 录像中',1);", "camSet('cam-r',s.rec,'● Recording',1);")
"var b=s.batt,l=b>=0&&b<=15&&!s.usb;document.getElementById('cam-l').setAttribute('d','M5 9h'+(11*Math.max(b,0)/100).toFixed(1)+'v6H5z');"
ZVP_SHARE_WEB_TEXT("camSet('cam-b',b>=0,'电量 '+b+'%'+(s.usb?' · 外接供电':l?' · 电量低':''),l);", "camSet('cam-b',b>=0,b+'%'+(s.usb?' · USB power':l?' · low':''),l);")
ZVP_SHARE_WEB_TEXT("var f=s.card===1&&s.free<2048;camSet('cam-c',s.card>=0,s.card?'剩余 '+camGb(s.free):'无存储卡',f||!s.card);", "var f=s.card===1&&s.free<2048;camSet('cam-c',s.card>=0,s.card?camGb(s.free)+(f?' left':' free'):'No card',f||!s.card);")
ZVP_SHARE_WEB_TEXT("document.getElementById('cam-ft').textContent=s.look||'无滤镜';document.getElementById('cam-f').setAttribute('aria-label','当前滤镜：'+(s.look||'无')+'。打开滤镜页');}", "document.getElementById('cam-ft').textContent=s.look||'No filter';document.getElementById('cam-f').setAttribute('aria-label','Filter on the camera: '+(s.look||'none')+'. Open Filters');}")
ZVP_SHARE_WEB_TEXT("function camLost(){document.getElementById('cam').hidden=false;camSet('cam-b',0,null,0);camSet('cam-c',0,null,0);camSet('cam-r',1,'相机没有响应，请检查 Wi-Fi',1);document.getElementById('cam-f').hidden=true;}", "function camLost(){document.getElementById('cam').hidden=false;camSet('cam-b',0,null,0);camSet('cam-c',0,null,0);camSet('cam-r',1,'Camera not responding. Check Wi-Fi',1);document.getElementById('cam-f').hidden=true;}")
"camTmr=setInterval(camTick,15000);document.addEventListener('visibilitychange',camTick);camTick();"
#endif
/* web/looks.js is only fetched when the tab is first opened. */
"var lkBusy=0;function looks(){var el=document.getElementById('lk');if(window.ZvpLooks)return ZvpLooks.show(el);if(lkBusy)return;lkBusy=1;var s=document.createElement('script');s.src='/looks.js';"
"s.onload=function(){lkBusy=0;if(el.style.display!=='none')ZvpLooks.show(el);};"
ZVP_SHARE_WEB_TEXT("s.onerror=function(){lkBusy=0;s.remove();toast('滤镜页加载失败，请重试');};document.head.appendChild(s);}", "s.onerror=function(){lkBusy=0;s.remove();toast('Could not load the filters. Try again');};document.head.appendChild(s);}")
"function fmtDay(d){var m=/^(\\d{4})-(\\d\\d)-(\\d\\d)$/.exec(d);if(!m)return d;var o={weekday:'short',day:'numeric',month:'short'};if(+m[1]!==new Date().getFullYear())o.year='numeric';return new Date(+m[1],m[2]-1,+m[3]).toLocaleDateString(document.documentElement.lang==='en'?undefined:'zh-CN',o);}"
"function cnt(id,t,n){var b=document.getElementById(id),x=document.createElement('small');b.textContent=t;x.textContent=n;b.appendChild(x);b.style.display=n||id==='c-all'||b.className.indexOf(' on')>0?'':'none';}"
"function resetGal(){lmTok++;lmBusy=0;off=0;items=[];lastGrpDate=null;lastGrid=null;document.getElementById('gal-body').innerHTML='';}"
"function setF(f,el){sdMode=0;flt=f;dateFlt='';document.getElementById('date-sel').value='';gen=Date.now();document.querySelectorAll('#v-gal>.bar .chip').forEach(function(c){c.className='chip';});el.className='chip on';document.getElementById('v-grid-wrap').style.display='block';document.getElementById('tools').className='tools';document.getElementById('v-fs').style.display='none';resetGal();renderSel();loadMore();}"
"function setDate(v){dateFlt=v||'';resetGal();loadMore();}"
"function toggleGrp(){grpDate=grpDate?0:1;var b=document.getElementById('btn-grp');b.className='chip'+(grpDate?' on':'');rerenderGal();}"
"function openSdMode(el){sdMode=1;document.querySelectorAll('#v-gal>.bar .chip').forEach(function(c){c.className='chip';});el.className='chip on';document.getElementById('v-grid-wrap').style.display='none';document.getElementById('tools').className='tools solo';document.getElementById('v-fs').style.display='block';renderSel();loadFs(fsPath);}"
ZVP_SHARE_WEB_TEXT("function refreshCur(){if(sdMode){loadFs(fsPath);toast('目录已刷新');}else{rescan();}}", "function refreshCur(){if(sdMode){loadFs(fsPath);toast('Folder refreshed');}else{rescan();}}")
"function fsUp(){if(fsParent)loadFs(fsParent);}"
"function loadFs(p){fetch('/api/fs?path='+encodeURIComponent(p||'')+'&_='+Date.now(),{cache:'no-store'}).then(r=>r.json()).then(d=>{"
ZVP_SHARE_WEB_TEXT("if(!d.ok){toast(d.err||'读取目录失败');return;}", "if(!d.ok){toast(d.err||'Could not read folder');return;}")
"fsPath=d.path||'A:/';fsParent=d.parent||'';fsFiles=[];"
"document.getElementById('fs-path').textContent=fsPath;"
"document.getElementById('fs-up').disabled=!fsParent;"
"var dr=document.getElementById('fs-drives');dr.innerHTML='';dr.style.display=(d.drives||[]).length>1?'':'none';"
"(d.drives||[]).forEach(function(dv){var b=document.createElement('button');b.className='chip'+(fsPath.indexOf(dv)===0?' on':'');b.textContent=dv;b.onclick=function(){loadFs(dv);};dr.appendChild(b);});"
"var ls=document.getElementById('fs-list');ls.innerHTML='';"
ZVP_SHARE_WEB_TEXT("if(!(d.items||[]).length){var em=document.createElement('div');em.style.cssText='color:var(--sub);font-size:15px;padding:40px 24px;text-align:center;';em.textContent='此目录为空';ls.appendChild(em);return;}", "if(!(d.items||[]).length){var em=document.createElement('div');em.style.cssText='color:var(--sub);font-size:15px;padding:40px 24px;text-align:center;';em.textContent='This folder is empty';ls.appendChild(em);return;}")
"(d.items||[]).forEach(function(it){var row=document.createElement('div');row.className='fsrow'+(sdSel[it.path]?' sel':'');row.dataset.path=it.path;"
"if(!it.is_dir&&(it.kind==='jpg'||it.kind==='arw'||it.kind==='mp4')){"
"var tw=document.createElement('div');tw.className='fsth-wrap';"
"var im=document.createElement('img');im.className='fsth';im.loading='lazy';im.src='/api/thumb?path='+encodeURIComponent(it.path)+'&v='+(it.size||0)+'_'+gen;tw.appendChild(im);"
"if(it.kind==='mp4'){var pl=document.createElement('div');pl.className='fsth-play';pl.textContent='▶\\uFE0E';tw.appendChild(pl);}"
"row.appendChild(tw);"
"}else{var ic=document.createElement('div');ic.className='fsic'+(it.is_dir?' dir':'');if(it.is_dir)ic.innerHTML=\"<svg class='ic' viewBox='0 0 24 24' aria-hidden='true'><path d='M3 7v11a1 1 0 0 0 1 1h16a1 1 0 0 0 1-1V9a1 1 0 0 0-1-1h-8l-2-3H4a1 1 0 0 0-1 1z'/></svg>\";else ic.textContent=it.kind==='file'?'FILE':it.kind;row.appendChild(ic);}"
"var info=document.createElement('div');info.className='fsinfo';"
"var nm=document.createElement('div');nm.className='fsnm';nm.textContent=it.name;info.appendChild(nm);"
ZVP_SHARE_WEB_TEXT("var sz=document.createElement('div');sz.className='fssz';sz.textContent=it.is_dir?'文件夹':(it.kind.toUpperCase()+' · '+fmtSz(it.size||0));info.appendChild(sz);row.appendChild(info);", "var sz=document.createElement('div');sz.className='fssz';sz.textContent=it.is_dir?'Folder':(it.kind.toUpperCase()+' · '+fmtSz(it.size||0));info.appendChild(sz);row.appendChild(info);")
"if(it.is_dir){row.onclick=function(){loadFs(it.path);};var ar=document.createElement('span');ar.style.color='var(--sub)';ar.innerHTML=\"<svg class='ic' viewBox='0 0 24 24' aria-hidden='true'><path d='M9 5l7 7-7 7'/></svg>\";row.appendChild(ar);}"
"else{fsFiles.push(it);szOf[it.path]=it.size||0;row.onclick=function(){if(it.kind==='jpg'||it.kind==='arw'||it.kind==='mp4'){openMod(it.path,it.name,it.kind,it.size);}else{if(sdSel[it.path])delete sdSel[it.path];else sdSel[it.path]=1;renderSel();}};"
ZVP_SHARE_WEB_TEXT("var dl=document.createElement('a');dl.className='btn';dl.textContent='下载';dl.href='/api/file?dl=1&path='+encodeURIComponent(it.path);dl.download=it.name;dl.onclick=function(e){e.stopPropagation();};row.appendChild(dl);", "var dl=document.createElement('a');dl.className='btn';dl.textContent='Download';dl.href='/api/file?dl=1&path='+encodeURIComponent(it.path);dl.download=it.name;dl.onclick=function(e){e.stopPropagation();};row.appendChild(dl);")
"var cb=mkChk(it);cb.style.position='relative';cb.onclick=function(e){e.stopPropagation();if(sdSel[it.path])delete sdSel[it.path];else sdSel[it.path]=1;renderSel();};row.appendChild(cb);}"
ZVP_SHARE_WEB_TEXT("ls.appendChild(row);});}).catch(function(){toast('网络异常');});}", "ls.appendChild(row);});}).catch(function(){toast('Connection error');});}")
ZVP_SHARE_WEB_TEXT("function mkChk(it){var b=document.createElement('button');b.className='chk';b.setAttribute('aria-label','选择 '+it.name);b.innerHTML=\"<svg class='ic' viewBox='0 0 24 24' aria-hidden='true'><path d='M5 13l5 5 9-11'/></svg>\";return b;}", "function mkChk(it){var b=document.createElement('button');b.className='chk';b.setAttribute('aria-label','Select '+it.name);b.innerHTML=\"<svg class='ic' viewBox='0 0 24 24' aria-hidden='true'><path d='M5 13l5 5 9-11'/></svg>\";return b;}")
"function mkCard(it){szOf[it.path]=it.size||0;var div=document.createElement('div');div.className='item'+(galSel[it.path]?' sel':'');div.dataset.path=it.path;div.dataset.date=it.date||'';"
"if(it.kind!=='jpg'){var bd=document.createElement('span');bd.className='badge';bd.textContent=it.kind;div.appendChild(bd);}"
"var ck=mkChk(it);ck.onclick=function(e){e.stopPropagation();if(galSel[it.path])delete galSel[it.path];else galSel[it.path]=1;renderSel();};div.appendChild(ck);"
"var tw=document.createElement('div');tw.className='twrap';tw.tabIndex=0;tw.setAttribute('role','button');tw.setAttribute('aria-label',it.name);tw.onkeydown=function(e){if(e.target===tw&&(e.key==='Enter'||e.key===' ')){e.preventDefault();tw.onclick();}};tw.onclick=function(){openMod(it.path,it.name,it.kind,it.size);};"
"var im=document.createElement('img');im.className='thumb';im.loading='lazy';im.src='/api/thumb?path='+encodeURIComponent(it.path)+'&v='+it.size+'_'+gen;tw.appendChild(im);"
"if(it.kind==='mp4'){var pl=document.createElement('div');pl.className='play';pl.textContent='▶\\uFE0E';tw.appendChild(pl);}"
"var fs=document.createElement('button');fs.className='star';fs.setAttribute('aria-label','★ '+it.name);fs.dataset.k=fKey(it);fs.textContent=favs[fKey(it)]?'★':'☆';fs.onclick=function(e){e.stopPropagation();togFav(it);};tw.appendChild(fs);"
/* A favorite missing from this card is only hidden: it may be on another card. */
"if(flt==='fav')im.onerror=function(){im.onerror=null;fetch(im.src).then(function(q){if(q.status===404){div.remove();items=items.filter(function(x){return x.path!==it.path;});}}).catch(function(){});};"
"div.appendChild(tw);"
"var mt=document.createElement('div');mt.className='meta';"
"var nm=document.createElement('span');nm.className='nm';nm.textContent=it.name;mt.appendChild(nm);"
"var sz=document.createElement('span');sz.className='sz';sz.textContent=fmtSz(it.size);mt.appendChild(sz);div.appendChild(mt);return div;}"
"function appendCards(list){var body=document.getElementById('gal-body');"
"if(!grpDate){if(!lastGrid){lastGrid=document.createElement('div');lastGrid.className='grid';body.appendChild(lastGrid);}list.forEach(function(it){lastGrid.appendChild(mkCard(it));});return;}"
ZVP_SHARE_WEB_TEXT("list.forEach(function(it){var dk=it.date||'未知日期';", "list.forEach(function(it){var dk=it.date||'Unknown date';")
"if(dk!==lastGrpDate||!lastGrid){lastGrpDate=dk;var hd=document.createElement('div');hd.className='dgrp-hd';"
"var sp=document.createElement('span');sp.textContent=fmtDay(dk);hd.appendChild(sp);"
ZVP_SHARE_WEB_TEXT("var bt=document.createElement('button');bt.className='dgrp-sel';bt.textContent='选当天';bt.onclick=function(){selByDate(dk);};hd.appendChild(bt);", "var bt=document.createElement('button');bt.className='dgrp-sel';bt.textContent='Select day';bt.onclick=function(){selByDate(dk);};hd.appendChild(bt);")
"body.appendChild(hd);lastGrid=document.createElement('div');lastGrid.className='grid';body.appendChild(lastGrid);}"
"lastGrid.appendChild(mkCard(it));});}"
"function rerenderGal(){lastGrpDate=null;lastGrid=null;document.getElementById('gal-body').innerHTML='';if(items.length)appendCards(items);}"
ZVP_SHARE_WEB_TEXT("function selByDate(dk){var sub=items.filter(function(it){return (it.date||'未知日期')===dk;});if(!sub.length)return;var allOn=sub.every(function(it){return !!galSel[it.path];});sub.forEach(function(it){if(allOn)delete galSel[it.path];else galSel[it.path]=1;});renderSel();}", "function selByDate(dk){var sub=items.filter(function(it){return (it.date||'Unknown date')===dk;});if(!sub.length)return;var allOn=sub.every(function(it){return !!galSel[it.path];});sub.forEach(function(it){if(allOn)delete galSel[it.path];else galSel[it.path]=1;});renderSel();}")
ZVP_SHARE_WEB_TEXT("function syncDateSel(dates){var sel=document.getElementById('date-sel');if(!sel)return;var prev=dateFlt;sel.innerHTML='<option value=\"\">全部日期</option>';(dates||[]).forEach(function(ds){var o=document.createElement('option');o.value=ds;o.textContent=fmtDay(ds);sel.appendChild(o);});sel.value=prev;}", "function syncDateSel(dates){var sel=document.getElementById('date-sel');if(!sel)return;var prev=dateFlt;sel.innerHTML='<option value=\"\">All days</option>';(dates||[]).forEach(function(ds){var o=document.createElement('option');o.value=ds;o.textContent=fmtDay(ds);sel.appendChild(o);});sel.value=prev;}")
"function loadFav(){var a=Object.keys(favs).map(function(k){return favs[k];}),ds={};a.forEach(function(it){if(it.date)ds[it.date]=1;});syncDateSel(Object.keys(ds).sort().reverse());"
"items=a.filter(function(it){return !dateFlt||it.date===dateFlt;}).sort(function(x,y){var m=x.date+x.path,n=y.date+y.path;return m<n?1:(m>n?-1:0);});off=fltTotal=items.length;document.getElementById('btn-more').style.display='none';"
ZVP_SHARE_WEB_TEXT("if(items.length)appendCards(items);else document.getElementById('gal-body').innerHTML='<div style=\"color:var(--sub);font-size:15px;line-height:1.5;padding:40px 24px;text-align:center;\">暂无收藏，点按照片上的 ☆ 即可收藏</div>';}", "if(items.length)appendCards(items);else document.getElementById('gal-body').innerHTML='<div style=\"color:var(--sub);font-size:15px;line-height:1.5;padding:40px 24px;text-align:center;\">No favourites yet. Tap ☆ on a photo to add it.</div>';}")
"function loadMore(){if(flt==='fav'){loadFav();return;}if(lmBusy)return;lmBusy=1;var tok=lmTok;var url='/api/media?type='+flt+'&offset='+off+'&limit='+pageSz+(dateFlt?'&date='+encodeURIComponent(dateFlt):'')+'&_='+gen;"
"fetch(url,{cache:'no-store'}).then(r=>r.json()).then(d=>{if(tok!==lmTok)return;lmBusy=0;"
ZVP_SHARE_WEB_TEXT("cnt('c-all','全部',d.total);", "cnt('c-all','All',d.total);")
"cnt('c-jpg','JPG',d.jpg);"
"cnt('c-arw','ARW',d.arw);"
"cnt('c-mp4','MP4',d.mp4);"
"if(off===0)syncDateSel(d.dates);"
"fltTotal=(d.filtered!==undefined)?d.filtered:d.total;"
"var list=d.items||[];"
ZVP_SHARE_WEB_TEXT("if(off===0&&list.length===0){document.getElementById('gal-body').innerHTML='<div style=\"color:var(--sub);font-size:15px;line-height:1.5;padding:40px 24px;text-align:center;\">当前分类暂无文件</div>';}", "if(off===0&&list.length===0){document.getElementById('gal-body').innerHTML='<div style=\"color:var(--sub);font-size:15px;line-height:1.5;padding:40px 24px;text-align:center;\">Nothing here yet. Take a photo, then tap refresh.</div>';}")
"else if(list.length){list.forEach(function(it){items.push(it);});appendCards(list);}"
"off+=list.length;syncMod();"
"var bm=document.getElementById('btn-more');"
ZVP_SHARE_WEB_TEXT("if(off<fltTotal&&list.length>0){bm.style.display='inline-flex';bm.textContent='加载更多 ('+off+' / '+fltTotal+')';}else{bm.style.display='none';}", "if(off<fltTotal&&list.length>0){bm.style.display='inline-flex';bm.textContent='Load more ('+off+' / '+fltTotal+')';}else{bm.style.display='none';}")
ZVP_SHARE_WEB_TEXT("}).catch(function(){if(tok!==lmTok)return;lmBusy=0;toast('加载失败，请检查 Wi-Fi 连接');});}", "}).catch(function(){if(tok!==lmTok)return;lmBusy=0;toast('Could not load. Check that you are still on the camera’s Wi-Fi');});}")
ZVP_SHARE_WEB_TEXT("function renderSel(){var s=curSel(),c=Object.keys(s).length;document.querySelectorAll('.item').forEach(function(d){d.className='item'+(galSel[d.dataset.path]?' sel':'');});document.querySelectorAll('.fsrow').forEach(function(d){d.className='fsrow'+(sdSel[d.dataset.path]?' sel':'');});document.getElementById('sel-cnt').textContent=sv?'正在保存 '+(sv.i+1)+' / '+sv.n:'已选 '+c+' 项';document.getElementById('dock-dl').textContent=sv?'停止':'下载';document.getElementById('dock').className='dock'+(c||sv?' show':'');}", "function renderSel(){var s=curSel(),c=Object.keys(s).length;document.querySelectorAll('.item').forEach(function(d){d.className='item'+(galSel[d.dataset.path]?' sel':'');});document.querySelectorAll('.fsrow').forEach(function(d){d.className='fsrow'+(sdSel[d.dataset.path]?' sel':'');});document.getElementById('sel-cnt').textContent=sv?'Saving '+(sv.i+1)+' of '+sv.n:c+' selected';document.getElementById('dock-dl').textContent=sv?'Stop':'Download';document.getElementById('dock').className='dock'+(c||sv?' show':'');}")
"function clearSel(){if(sv)svStop();if(sdMode)sdSel={};else galSel={};renderSel();}"
"function toggleAll(){var src=sdMode?fsFiles:items,s=curSel();if(Object.keys(s).length===src.length&&src.length>0){clearSel();return;}if(sdMode)sdSel={};else galSel={};s=curSel();src.forEach(function(it){s[it.path]=1;});renderSel();}"
/* The page fetches the files one after another and hands them to the browser, either each by
 * itself or packed into ZIPs of up to 250 MB. The ZIP is made here and not by the camera: Chrome
 * on Android never finished the camera's own ZIP stream. A saved file loses its tick, so what is
 * left can be tried again. Files too large for the page's memory go out as plain links. */
"var sv=null,zipOn=1;try{zipOn=localStorage.getItem('zvzip')==='0'?0:1;}catch(e){}"
"function zipNote(){document.getElementById('dl-zip').checked=!!zipOn;"
ZVP_SHARE_WEB_TEXT("document.getElementById('dl-note').textContent=zipOn?'每个 ZIP 最大约 250 MB，保存完成前请保持此页面打开。关闭后逐张保存。':'逐张保存，请保持此页面打开。浏览器询问时请允许下载多个文件。';}", "document.getElementById('dl-note').textContent=zipOn?'Large selections become several ZIPs of about 250 MB. Keep this page open until they are saved.':'Photos are saved one after another. Keep this page open, and allow multiple downloads if the browser asks.';}")
"function setZip(v){zipOn=v?1:0;zipNote();try{localStorage.setItem('zvzip',v?'1':'0');}catch(e){}}zipNote();"
"function svStop(){var j=sv;sv=null;if(j&&j.ac)j.ac.abort();renderSel();}"
"var crcT=null;function crc32(u){var i,k,c;if(!crcT){crcT=new Uint32Array(256);for(i=0;i<256;i++){for(c=i,k=0;k<8;k++)c=c&1?0xEDB88320^(c>>>1):c>>>1;crcT[i]=c;}}"
"for(c=-1,i=0,k=u.length;i<k;i++)c=crcT[(c^u[i])&255]^(c>>>8);return(c^-1)>>>0;}"
"function le(f){var n=0,i=0;f.forEach(function(x){n+=x[0];});var v=new DataView(new ArrayBuffer(n));f.forEach(function(x){if(x[0]===2)v.setUint16(i,x[1],true);else v.setUint32(i,x[1],true);i+=x[0];});return v.buffer;}"
"function p2(n){return(n<10?'0':'')+n;}"
"function zipNew(){return{b:[],c:[],k:[],u:{},off:0,cd:0};}"
"function zipAdd(z,p,n,buf){var t=new Date(),d=n.lastIndexOf('.'),m=n,x=1;while(z.u[m]){x++;m=n.slice(0,d)+'_'+x+n.slice(d);}z.u[m]=1;"
"var e=encodeURIComponent(m).replace(/%../g,'x').length,h=[[2,20],[2,2048],[2,0],[2,t.getHours()<<11|t.getMinutes()<<5|t.getSeconds()>>1],[2,(t.getFullYear()-1980)<<9|(t.getMonth()+1)<<5|t.getDate()],[4,crc32(new Uint8Array(buf))],[4,buf.byteLength],[4,buf.byteLength],[2,e],[2,0]];"
"z.b.push(le([[4,0x04034B50]].concat(h)),m,new Blob([buf]));z.c.push(le([[4,0x02014B50],[2,20]].concat(h,[[2,0],[2,0],[2,0],[4,0],[4,z.off]])),m);"
"z.off+=30+e+buf.byteLength;z.cd+=46+e;z.k.push(p);}"
"function zipSave(z,g){var t=new Date(),n=z.k.length;saveBlob(new Blob(z.b.concat(z.c,[le([[4,0x06054B50],[2,0],[2,0],[2,n],[2,n],[4,z.cd],[4,z.off],[2,0]])]),{type:'application/zip'}),"
"'ZV-E10_'+t.getFullYear()+p2(t.getMonth()+1)+p2(t.getDate())+'_'+p2(t.getHours())+p2(t.getMinutes())+p2(t.getSeconds())+'_'+g+'.zip');}"
"function saveBlob(b,n){var o=URL.createObjectURL(b);dlUrl(o,n);setTimeout(function(){URL.revokeObjectURL(o);},60000);}"
"function svRun(ks,zip){var S=curSel(),j={i:0,n:ks.length,bad:0,ac:null},z=null,g=0;sv=j;renderSel();"
"var put=function(){if(!z)return;zipSave(z,++g);z.k.forEach(function(p){delete S[p];});z=null;};"
"var next=function(ok,wait){if(sv!==j)return;if(!ok)j.bad++;j.i++;"
"if(j.i<j.n){renderSel();setTimeout(function(){go(0);},wait);return;}put();sv=null;renderSel();"
ZVP_SHARE_WEB_TEXT("toast(j.bad?j.bad+' 个文件未保存，仍为选中状态':'已保存 '+j.n+' 个文件');};", "toast(j.bad?j.bad+' not saved. They are still selected':j.n+' files saved');};")
"var go=function(k){if(sv!==j)return;var p=ks[j.i],n=p.split('/').pop(),q=szOf[p]||0,u='/api/file?dl=1&path='+encodeURIComponent(p);"
"if(q>2e8){dlUrl(u,n);delete S[p];next(1,4000);return;}"
"if(z&&(z.off+q>25e7||z.k.length>=500))put();"
"j.ac=window.AbortController?new AbortController():null;"
"fetch(u,j.ac?{signal:j.ac.signal}:{}).then(function(r){if(!r.ok)throw 0;return zip?r.arrayBuffer():r.blob();}).then(function(b){if(sv!==j)return;"
"if(q&&(zip?b.byteLength:b.size)!==q)throw 0;if(zip){z=z||zipNew();zipAdd(z,p,n,b);next(1,0);}else{saveBlob(b,n);delete S[p];next(1,400);}"
"}).catch(function(){if(sv!==j)return;if(k<2)setTimeout(function(){go(k+1);},1500);else next(0,400);});};go(0);}"
"function dlUrl(u,n){var a=document.createElement('a');a.href=u;a.download=n||'';document.body.appendChild(a);a.click();document.body.removeChild(a);}"
"function dlSel(){if(sv){svStop();return;}var ks=Object.keys(curSel());if(!ks.length)return;"
"if(ks.length===1){dlUrl('/api/file?dl=1&path='+encodeURIComponent(ks[0]),ks[0].split('/').pop());return;}svRun(ks,zipOn);}"
ZVP_SHARE_WEB_TEXT("function pushSel(){var ks=Object.keys(curSel());if(!ks.length)return;fetch('/api/ftp_push',{method:'POST',headers:{'Content-Type':'application/json'},body:JSON.stringify({paths:ks})}).then(r=>r.json()).then(res=>{if(!res.ok){toast(res.err||'请先在设置填写 FTP 地址');return;}toast('已加入 FTP 推送队列 ('+res.queued+' 项)');clearSel();});}", "function pushSel(){var ks=Object.keys(curSel());if(!ks.length)return;fetch('/api/ftp_push',{method:'POST',headers:{'Content-Type':'application/json'},body:JSON.stringify({paths:ks})}).then(r=>r.json()).then(res=>{if(!res.ok){toast(res.err||'Add a server address in Setup first');return;}toast(res.queued+' files waiting to upload');clearSel();});}")
ZVP_SHARE_WEB_TEXT("function pushPending(){fetch('/api/ftp_push',{method:'POST',body:'{}'}).then(r=>r.json()).then(res=>{if(!res.ok){toast(res.err||'请先保存 FTP 地址');return;}toast('已入队 '+res.queued+' 个文件，正在后台推送');pollFtp();});}", "function pushPending(){fetch('/api/ftp_push',{method:'POST',body:'{}'}).then(r=>r.json()).then(res=>{if(!res.ok){toast(res.err||'Save a server address first');return;}toast(res.queued+' files waiting to upload');pollFtp();});}")
ZVP_SHARE_WEB_TEXT("var ftpTmr=null;function pollFtp(){fetch('/api/ftp_status').then(r=>r.json()).then(s=>{var el=document.getElementById('ftp-st');if(el){var sp=(s.kbps>0)?(' · '+s.kbps+'KB/s'):'';el.textContent='FTP: '+(s.status||'待命')+' | 成功:'+s.sent_ok+' 队列:'+s.queued+(s.uploading?' ('+s.pct+'%)':'')+sp;}if(!ftpTmr)ftpTmr=setInterval(function(){if(document.getElementById('v-cfg').className.indexOf('on')>=0)pollFtp();},1800);});}", "var ftpTmr=null;function pollFtp(){fetch('/api/ftp_status').then(r=>r.json()).then(s=>{var el=document.getElementById('ftp-st');if(el){var sp=(s.kbps>0)?(' · '+s.kbps+'KB/s'):'';el.textContent=(s.status||'Idle')+' · '+s.sent_ok+' uploaded · '+s.queued+' waiting'+(s.uploading?' ('+s.pct+'%)':'')+sp;}if(!ftpTmr)ftpTmr=setInterval(function(){if(document.getElementById('v-cfg').className.indexOf('on')>=0)pollFtp();},1800);});}")
ZVP_SHARE_WEB_TEXT("function fillMyIp(){fetch('/api/myip').then(r=>r.json()).then(d=>{if(!d.ok||!d.ip){toast('无法识别当前设备 IP');return;}var el=document.getElementById('ftp_url');var cur=(el.value||'').trim();if(cur){var m=cur.match(/^([a-zA-Z]+:\\/\\/)?([^:\\/]+)(:\\d+)?(\\/.*)?$/);var proto=(m&&m[1])?m[1]:'ftp://';var port=(m&&m[3])?m[3]:':2121';var pth=(m&&m[4])?m[4]:'';el.value=proto+d.ip+port+pth;}else{el.value='ftp://'+d.ip+':2121';}toast('已填入当前设备 IP: '+d.ip);});}", "function fillMyIp(){fetch('/api/myip').then(r=>r.json()).then(d=>{if(!d.ok||!d.ip){toast('Could not determine this device IP');return;}var el=document.getElementById('ftp_url');var cur=(el.value||'').trim();if(cur){var m=cur.match(/^([a-zA-Z]+:\\/\\/)?([^:\\/]+)(:\\d+)?(\\/.*)?$/);var proto=(m&&m[1])?m[1]:'ftp://';var port=(m&&m[3])?m[3]:':2121';var pth=(m&&m[4])?m[4]:'';el.value=proto+d.ip+port+pth;}else{el.value='ftp://'+d.ip+':2121';}toast('Device IP filled in: '+d.ip);});}")
"function openMod(p,n,k,sz){var v='&v='+(sz||0)+'_'+gen;cur=modList().filter(function(x){return x.path===p;})[0]||{path:p,name:n,kind:k,size:sz};syncMod();"
ZVP_SHARE_WEB_TEXT("var dl=document.getElementById('mod-dl');dl.href='/api/file?dl=1&path='+encodeURIComponent(p);dl.download=n;", "var dl=document.getElementById('mod-dl');dl.href='/api/file?dl=1&path='+encodeURIComponent(p);dl.download=n;")
"var im=document.getElementById('mod-img'),vd=document.getElementById('mod-vid'),ld=document.getElementById('mod-ld'),hb=document.getElementById('mod-hq');im.onload=im.onerror=null;im.className='';hb.style.display='none';"
"if(k==='mp4'){ld.style.display='none';im.style.display='none';im.removeAttribute('src');document.getElementById('mod-w').style.display='none';vd.style.display='block';vd.poster='/api/thumb?preview=1&path='+encodeURIComponent(p)+v;vd.src='/api/file?path='+encodeURIComponent(p);}"
"else{vd.pause();vd.removeAttribute('src');vd.load();vd.style.display='none';document.getElementById('mod-w').style.display='flex';im.style.display='none';ld.style.display='block';"
/* A JPG without an embedded preview only yields the 160px thumbnail: load the photo itself. */
"var std='/api/thumb?preview=1&path='+encodeURIComponent(p)+v,org='/api/file?path='+encodeURIComponent(p)+v,full=0,hq=0;"
"var big=function(){if(k!=='jpg'||full||hq)return false;full=1;im.src=org;return true;};"
"im.onload=function(){if(!hq&&im.naturalWidth<=320&&big())return;ld.style.display='none';im.style.display='block';hb.disabled=false;"
ZVP_SHARE_WEB_TEXT("hb.textContent=hq?'标准画质':'原图画质';", "hb.textContent=hq?'Standard quality':'Full quality';")
"hb.style.display=(k==='jpg'&&!full)?'inline-flex':'none';};"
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
"var cfgOk=0;function cfgVis(){var g=function(i){return document.getElementById(i);},sh=function(i,v){g(i).className=v?'':'off';},sta=g('wifi_mode').value==='1';sh('cfg-ap',!sta);sh('cfg-sta',sta);sh('cfg-ls',g('localsend_enabled').checked);sh('cfg-ftp',g('ftp_enabled').checked);}"
"function loadCfg(){fetch('/api/config').then(r=>r.json()).then(c=>{"
"['wifi_mode','ap_ssid','ap_pass','ap_channel','sta_ssid','sta_pass','localsend_alias','ftp_url','ftp_user','ftp_pass','ftp_remote_dir'].forEach(function(k){var el=document.getElementById(k);if(el&&c[k]!==undefined)el.value=c[k];});"
"['localsend_enabled','localsend_https','ftp_enabled','ftp_auto_push','ftp_include_raw'].forEach(function(k){var el=document.getElementById(k);if(el)el.checked=!!c[k];});cfgOk=1;cfgVis();});}"
ZVP_SHARE_WEB_TEXT("function saveCfg(apply){if(!cfgOk){loadCfg();toast('尚未读取到相机设置，请重试');return;}var o={};", "function saveCfg(apply){if(!cfgOk){loadCfg();toast('The camera’s settings have not loaded yet. Try again');return;}var o={};")
"['ap_ssid','ap_pass','sta_ssid','sta_pass','localsend_alias','ftp_url','ftp_user','ftp_pass','ftp_remote_dir'].forEach(function(k){o[k]=document.getElementById(k).value;});"
"o.wifi_mode=+document.getElementById('wifi_mode').value;o.ap_channel=+document.getElementById('ap_channel').value;"
"['localsend_enabled','localsend_https','ftp_enabled','ftp_auto_push','ftp_include_raw'].forEach(function(k){o[k]=document.getElementById(k).checked?1:0;});"
"fetch('/api/config',{method:'POST',headers:{'Content-Type':'application/json'},body:JSON.stringify(o)}).then(r=>r.json()).then(res=>{"
ZVP_SHARE_WEB_TEXT("if(!res.ok){toast('保存失败');return;}if(!apply){toast('已保存到相机');return;}", "if(!res.ok){toast('Could not save settings');return;}if(!apply){toast('Saved on the camera');return;}")
ZVP_SHARE_WEB_TEXT("toast('配置已保存，正在重启相机 Wi-Fi...');fetch('/api/apply_wifi',{method:'POST'});});}", "toast('Settings saved. Restarting camera Wi-Fi...');fetch('/api/apply_wifi',{method:'POST'});});}")
"loadMore();"
"</script></body></html>";

#undef ZVP_SHARE_WEB_TEXT

#endif /* ZVP_SHARE_WEB_H */
