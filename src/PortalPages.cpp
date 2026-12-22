/**
 * ============================================================
 *  SmartIoT Core -- WiFi Manager
 *  File    : PortalPages.cpp
 *  Version : 1.2.0
 *  Target  : ESP8266 & ESP32 / Arduino Framework
 * ============================================================
 *
 *  Contains ALL HTML for the captive portal.
 *  No WiFi logic. No state machine. Pure presentation.
 *
 *  PROGMEM Strategy:
 *    Static HTML sections stored in PROGMEM (flash).
 *    Dynamic values inserted at runtime via String concatenation.
 *    This keeps RAM free during normal operation.
 *    HTML is only loaded into RAM when a page is requested.
 *
 * ============================================================
 */

#include "PortalPages.h"
#if defined(ESP32)
  #include <WiFi.h>
  #define SMARTWIFI_ENC_OPEN WIFI_AUTH_OPEN
#else
  #include <ESP8266WiFi.h>
  #define SMARTWIFI_ENC_OPEN ENC_TYPE_NONE
#endif

// ─────────────────────────────────────────────────────────────
//  PROGMEM HTML Sections
//  Each section is a static chunk stored in flash.
//  FPSTR() converts them to String at runtime.
//  Split into logical sections so dynamic values
//  can be inserted between them.
// ─────────────────────────────────────────────────────────────

// ── HTML Escaping Helper ─────────────────────────────────────
//  Escapes &, <, >, ", ' for safe HTML text and attribute use.

static String escapeHtml(const String& input)
{
    String out;
    out.reserve(input.length() + 8);
    for (size_t i = 0; i < input.length(); i++)
    {
        char c = input.charAt(i);
        switch (c)
        {
            case '&':  out += F("&amp;");  break;
            case '<':  out += F("&lt;");   break;
            case '>':  out += F("&gt;");   break;
            case '"':  out += F("&quot;"); break;
            case '\'': out += F("&#39;");  break;
            default:   out += c;           break;
        }
    }
    return out;
}

// ── Portal Page: Head + CSS ──────────────────────────────────

static const char _HTML_HEAD_TOP[] PROGMEM =
    "<!DOCTYPE html><html><head>"
    "<meta charset='UTF-8'>"
    "<meta name='viewport' content='width=device-width,initial-scale=1'>"
    "<title>";

static const char _HTML_HEAD_CSS[] PROGMEM =
    " Setup</title>"
    "<style>"
    "body{font-family:Arial,sans-serif;background:#1a1a2e;color:#eee;"
         "margin:0;padding:10px;}"
    ".card{background:#16213e;border-radius:10px;padding:20px;"
          "max-width:400px;margin:10px auto;"
          "box-shadow:0 4px 15px rgba(0,0,0,0.3);}"
    "h1{color:#0f9b8e;text-align:center;margin:0 0 5px 0;font-size:22px;}"
    "h2{color:#0f9b8e;font-size:16px;margin:15px 0 10px 0;"
       "border-bottom:1px solid #0f9b8e;padding-bottom:5px;}"
    ".device{text-align:center;color:#aaa;font-size:13px;margin-bottom:15px;}"
    "label{display:block;font-size:13px;color:#aaa;margin:10px 0 4px 0;}"
    "input[type=text]{"
        "width:100%;padding:10px;border:1px solid #0f9b8e;"
        "border-radius:6px;background:#0d1b2a !important;"
        "color:#eee !important;-webkit-text-fill-color:#eee !important;"
        "font-size:14px;box-sizing:border-box;}"
    "input:-webkit-autofill,"
    "input:-webkit-autofill:hover,"
    "input:-webkit-autofill:focus,"
    "input:-webkit-autofill:active{"
        "-webkit-box-shadow:0 0 0 30px #0d1b2a inset !important;"
        "-webkit-text-fill-color:#eee !important;}"
    ".pw-wrap{position:relative;display:flex;align-items:stretch;}"
    ".pw-wrap input{flex:1;min-width:0;padding:10px 44px 10px 10px;"
                   "border:1px solid #0f9b8e;border-radius:6px;"
                   "background:#0d1b2a !important;color:#eee !important;"
                   "-webkit-text-fill-color:#eee !important;"
                   "font-size:14px;box-sizing:border-box;}"
    ".pw-wrap input:focus{"
        "outline:none;"
        "-webkit-box-shadow:0 0 0 30px #0d1b2a inset !important;"
        "-webkit-text-fill-color:#eee !important;}"
    ".eye-btn{"
        "position:absolute;right:8px;top:0;bottom:0;margin:auto 0;"
        "background:none;border:none;color:#0f9b8e;cursor:pointer;"
        "font-size:16px;padding:0;width:28px;height:28px;"
        "display:flex;align-items:center;justify-content:center;}"
    ".eye-btn:hover{color:#fff;}"
    "button{"
        "width:100%;padding:12px;background:#0f9b8e;color:#fff;"
        "border:none;border-radius:6px;font-size:16px;"
        "cursor:pointer;margin-top:15px;}"
    "button:hover{background:#0d8a7e;}"
    ".scan-btn{"
        "background:#1a1a2e;border:1px solid #0f9b8e;"
        "color:#0f9b8e;padding:8px;border-radius:6px;"
        "cursor:pointer;font-size:13px;width:100%;margin-top:8px;}"
    ".net-row{"
        "padding:10px;border-bottom:1px solid #2a2a4e;"
        "cursor:pointer;display:flex;justify-content:space-between;"
        "align-items:center;border-radius:6px;}"
    ".net-row:hover{background:#0d1b2a;}"
    ".net-left{display:flex;align-items:center;gap:8px;}"
    ".net-ssid{font-size:14px;}"
    ".net-rssi{font-size:11px;color:#aaa;}"
    ".lock{font-size:12px;color:#aaa;}"
    ".bars{display:flex;align-items:flex-end;gap:2px;height:16px;}"
    ".bar{width:4px;background:#2a2a4e;border-radius:1px;}"
    ".bar.on{background:#0f9b8e;}"
    ".b1{height:4px;}.b2{height:7px;}.b3{height:11px;}.b4{height:15px;}"
    "#scan-list{"
        "max-height:200px;overflow-y:auto;margin-top:8px;"
        "border:1px solid #2a2a4e;border-radius:6px;}"
    "#scan-status{font-size:13px;color:#aaa;text-align:center;padding:10px;}"
    ".chk-row{display:flex;align-items:center;gap:8px;margin-top:16px;"
             "cursor:pointer;font-size:14px;color:#0f9b8e;user-select:none;}"
    ".chk-row input{width:16px;height:16px;accent-color:#0f9b8e;margin:0;}"
    ".static-box{margin-top:6px;padding:10px 12px 12px 12px;"
                "border:1px solid #2a2a4e;border-radius:6px;background:#121b33;}"
    ".hide{display:none;}"
    "</style></head><body>"
    "<div class='card'>"
    "<h1>";

static const char _HTML_HEAD_DEVICE[] PROGMEM =
    " Setup</h1>"
    "<div class='device'>Device: ";

// ── Portal Page: Network Scanner Section ─────────────────────

static const char _HTML_SCANNER[] PROGMEM =
    "</div>"
    "<h2>Available Networks</h2>"
    "<div id='scan-list'>"
    "<div id='scan-status'>Scanning...</div>"
    "</div>"
    "<button type='button' class='scan-btn' onclick='startScan(true)'>&#8635; Scan Again</button>";

// ── Portal Page: WiFi1 Fields ────────────────────────────────

static const char _HTML_WIFI1[] PROGMEM =
    "<h2>WiFi 1 - Primary</h2>"
    "<label>SSID</label>"
    "<input type='text' id='w1ssid' name='wifi1_ssid' "
           "placeholder='Network name' autocomplete='off'><br>"
    "<label>Password</label>"
    "<div class='pw-wrap'>"
    "<input type='password' id='w1pass' name='wifi1_pass' "
           "placeholder='Password' autocomplete='new-password'>"
    "<button class='eye-btn' type='button' id='eye1' "
            "onclick='togglePw(\"w1pass\",\"eye1\")'>&#128065;</button>"
    "</div>";

// ── Portal Page: WiFi2 Fields ────────────────────────────────

static const char _HTML_WIFI2[] PROGMEM =
    "<h2>WiFi 2 - Backup</h2>"
    "<label>SSID</label>"
    "<input type='text' id='w2ssid' name='wifi2_ssid' "
           "placeholder='Network name (optional)' "
           "autocomplete='off' autocorrect='off' spellcheck='false'><br>"
    "<label>Password</label>"
    "<div class='pw-wrap'>"
    "<input type='password' id='w2pass' name='wifi2_pass' "
           "placeholder='Password' autocomplete='new-password' "
           "autocorrect='off' autocapitalize='off'>"
    "<button class='eye-btn' type='button' id='eye2' "
            "onclick='togglePw(\"w2pass\",\"eye2\")'>&#128065;</button>"
    "</div>";

// ── Portal Page: Save Button + Card Close ────────────────────

static const char _HTML_SAVE_BTN[] PROGMEM =
    "<button type='button' id='save-btn' onclick='saveConfig()'>Save &amp; Connect</button>"
    "</div>";

// ── Portal Page: JavaScript ──────────────────────────────────

static const char _HTML_JS[] PROGMEM =
    "<script>"

    // Fix autofill background color
    "function fixStyle(f){"
        "f.style.setProperty('background-color','#0d1b2a','important');"
        "f.style.setProperty('-webkit-text-fill-color','#eee','important');"
        "f.style.setProperty('color','#eee','important');"
        "f.style.setProperty('box-shadow','0 0 0 30px #0d1b2a inset','important');"
        "f.style.setProperty('-webkit-box-shadow','0 0 0 30px #0d1b2a inset','important');"
    "}"

    // Toggle password show/hide
    "function togglePw(id,btnId){"
        "var f=document.getElementById(id);"
        "var b=document.getElementById(btnId);"
        "var val=f.value;"
        "if(f.type==='password'){"
            "f.type='text';"
            "b.innerHTML='&#128064;';"
            "b.style.color='#fff';"
        "}else{"
            "f.type='password';"
            "b.innerHTML='&#128065;';"
            "b.style.color='#0f9b8e';"
        "}"
        "f.value=val;"
        "setTimeout(function(){fixStyle(f);},10);"
        "setTimeout(function(){fixStyle(f);},100);"
    "}"

    // Track last focused SSID field
    "var lastFocused='w1ssid';"
    "document.addEventListener('DOMContentLoaded',function(){"
        "document.getElementById('w1ssid')"
            ".addEventListener('focus',function(){lastFocused='w1ssid';});"
        "document.getElementById('w2ssid')"
            ".addEventListener('focus',function(){lastFocused='w2ssid';});"

        // Fix autofill on all inputs
        "var inputs=document.querySelectorAll('input');"
        "for(var i=0;i<inputs.length;i++){"
            "inputs[i].addEventListener('focus',function(){fixStyle(this);});"
            "inputs[i].addEventListener('input',function(){fixStyle(this);});"
            "inputs[i].addEventListener('animationstart',function(){"
                "fixStyle(this);"
            "});"
        "}"
        "setTimeout(function(){"
            "var ins=document.querySelectorAll('input');"
            "for(var i=0;i<ins.length;i++) fixStyle(ins[i]);"
        "},200);"

        // Auto scan on page load
        "startScan(false);"
    "});"

    // Smart network selection
    "function selectNet(ssid){"
        "var w1=document.getElementById('w1ssid');"
        "var w2=document.getElementById('w2ssid');"
        "if(lastFocused==='w2ssid'){"
            "w2.value=ssid;"
            "document.getElementById('w2pass').focus();"
        "}else if(w1.value.trim()===''){"
            "w1.value=ssid;"
            "document.getElementById('w1pass').focus();"
        "}else{"
            "w2.value=ssid;"
            "document.getElementById('w2pass').focus();"
        "}"
    "}"

    // Toggle static IP fields visibility
    "function toggleStatic(){"
        "var cb=document.getElementById('use-static');"
        "var bx=document.getElementById('static-box');"
        "if(cb&&bx){bx.className=cb.checked?'static-box':'static-box hide';}"
    "}"

    // Validate dotted IPv4 string
    "function validIP(s){"
        "var p=s.split('.');if(p.length!==4)return false;"
        "for(var i=0;i<4;i++){if(!/^\\d{1,3}$/.test(p[i]))return false;"
        "var n=parseInt(p[i],10);if(n<0||n>255)return false;}return true;"
    "}"

    // Save credentials, static IP & custom parameters via XHR POST
    "function saveConfig(){"
        "var w1=document.getElementById('w1ssid').value.trim();"
        "var p1=document.getElementById('w1pass').value;"
        "var w2=document.getElementById('w2ssid').value.trim();"
        "var p2=document.getElementById('w2pass').value;"
        "if(!w1){alert('WiFi 1 SSID cannot be empty');return;}"
        "if(w1.length>32||w2.length>32){alert('SSID must be 32 characters or less');return;}"
        "if(p1.length>64||p2.length>64){alert('Password must be 64 characters or less');return;}"
        "var data='wifi1_ssid='+encodeURIComponent(w1)"
            "+'&wifi1_pass='+encodeURIComponent(p1)"
            "+'&wifi2_ssid='+encodeURIComponent(w2)"
            "+'&wifi2_pass='+encodeURIComponent(p2);"
        "var cb=document.getElementById('use-static');"
        "if(cb&&cb.checked){"
            "var sip=document.getElementById('sip').value.trim();"
            "var sgw=document.getElementById('sgw').value.trim();"
            "var ssn=document.getElementById('ssn').value.trim();"
            "var sdns=document.getElementById('sdns').value.trim()||'8.8.8.8';"
            "if(!validIP(sip)||!validIP(sgw)||!validIP(ssn)||!validIP(sdns)){"
                "alert('Please enter valid IPv4 addresses for Static IP settings');return;}"
            "data+='&use_static=1&static_ip='+encodeURIComponent(sip)"
                "+'&static_gw='+encodeURIComponent(sgw)"
                "+'&static_sn='+encodeURIComponent(ssn)"
                "+'&static_dns='+encodeURIComponent(sdns);"
        "}else{data+='&use_static=0';}"
        "var params=document.querySelectorAll('[data-param]');"
        "for(var i=0;i<params.length;i++){"
            "data+='&p_'+encodeURIComponent(params[i].getAttribute('data-param'))"
                "+'='+encodeURIComponent(params[i].value);"
        "}"
        "var btn=document.getElementById('save-btn');"
        "if(btn){btn.disabled=true;btn.textContent='Saving...';}"
        "var x=new XMLHttpRequest();"
        "x.open('POST','/save',true);"
        "x.setRequestHeader('Content-Type','application/x-www-form-urlencoded');"
        "x.onload=function(){"
            "document.open();"
            "document.write(x.responseText);"
            "document.close();"
        "};"
        "x.onerror=function(){"
            "if(btn){btn.disabled=false;btn.textContent='Save & Connect';}"
            "alert('Connection error - please try again');"
        "};"
        "x.send(data);"
    "}"

    // Network scan polling
    "var scanTimer=null;"
    "function pollScan(url){"
        "fetch(url).then(function(r){return r.text();}).then(updateScan)"
        ".catch(function(){"
            "document.getElementById('scan-list').innerHTML="
                "'<div id=\"scan-status\">Scan failed - tap Scan Again</div>';"
        "});"
    "}"
    "function startScan(force){"
        "if(scanTimer){clearTimeout(scanTimer);scanTimer=null;}"
        "document.getElementById('scan-list').innerHTML="
            "'<div id=\"scan-status\">Scanning...</div>';"
        "pollScan(force?'/scan?refresh=1':'/scan');"
    "}"
    "function updateScan(data){"
        "if(data==='scanning'){"
            "scanTimer=setTimeout(function(){pollScan('/scan');},1000);"
            "return;"
        "}"
        "if(data==='none'){"
            "document.getElementById('scan-list').innerHTML="
                "'<div id=\"scan-status\">No networks found</div>';"
            "return;"
        "}"
        "document.getElementById('scan-list').innerHTML=data;"
    "}"

    "</script></body></html>";

// ── Live Connecting & IP Display Page ────────────────────────

static const char _HTML_CONN_HEAD[] PROGMEM =
    "<!DOCTYPE html><html><head>"
    "<meta charset='UTF-8'>"
    "<meta name='viewport' content='width=device-width,initial-scale=1'>"
    "<title>Connecting...</title>"
    "<style>"
    "body{font-family:Arial,sans-serif;background:#1a1a2e;color:#eee;"
         "margin:0;padding:16px;text-align:center;}"
    ".card{background:#16213e;border-radius:10px;padding:24px;"
          "max-width:400px;margin:16px auto;"
          "box-shadow:0 4px 15px rgba(0,0,0,0.3);}"
    "h2{color:#0f9b8e;margin:10px 0 8px 0;font-size:20px;}"
    ".err-title{color:#e94560;}"
    ".ssid{color:#fff;font-size:16px;font-weight:bold;margin:8px 0 14px 0;"
          "word-break:break-word;}"
    ".msg{color:#aaa;font-size:13px;line-height:1.5;margin:8px 0;}"
    ".spinner{width:46px;height:46px;border:4px solid #2a2a4e;"
             "border-top-color:#0f9b8e;border-radius:50%;"
             "margin:10px auto 14px auto;animation:sp 0.9s linear infinite;}"
    "@keyframes sp{to{transform:rotate(360deg);}}"
    ".tick{font-size:56px;color:#0f9b8e;line-height:1;}"
    ".cross{font-size:56px;color:#e94560;line-height:1;}"
    ".ip-box{background:#0d1b2a;border:1px solid #0f9b8e;border-radius:8px;"
            "padding:14px 12px;margin:14px 0;}"
    ".ip-label{font-size:11px;color:#aaa;text-transform:uppercase;"
              "letter-spacing:1px;margin-bottom:4px;}"
    ".ip-val{font-size:24px;font-weight:bold;color:#0f9b8e;"
            "text-decoration:none;display:inline-block;margin:4px 0;"
            "letter-spacing:0.5px;}"
    ".ip-val:hover{color:#fff;}"
    ".meta{display:flex;justify-content:space-around;font-size:12px;"
          "color:#aaa;margin-top:10px;padding-top:10px;"
          "border-top:1px solid #2a2a4e;}"
    ".meta b{color:#eee;}"
    ".btn{width:100%;padding:11px;background:#0f9b8e;color:#fff;border:none;"
         "border-radius:6px;font-size:15px;cursor:pointer;margin-top:10px;}"
    ".btn:hover{background:#0d8a7e;}"
    ".btn-sec{background:#1a1a2e;border:1px solid #0f9b8e;color:#0f9b8e;}"
    ".btn-sec:hover{background:#0d1b2a;}"
    ".copy-btn{background:#16213e;border:1px solid #0f9b8e;color:#0f9b8e;"
              "padding:6px 14px;border-radius:5px;font-size:12px;"
              "cursor:pointer;margin-top:6px;}"
    ".copy-btn:hover{background:#0f9b8e;color:#fff;}"
    ".mdns-row{font-size:13px;color:#ccc;margin-top:8px;word-break:break-all;}"
    ".mdns-row a{color:#0f9b8e;text-decoration:none;font-weight:bold;}"
    ".mdns-row a:hover{color:#fff;}"
    "#count{color:#0f9b8e;font-size:22px;font-weight:bold;margin:4px 0;}"
    ".hide{display:none;}"
    "</style></head><body>"
    "<div class='card'>"
    "<div id='v-conn'>"
      "<div class='spinner'></div>"
      "<h2>Connecting to WiFi...</h2>"
      "<div class='ssid' id='c-ssid'>";

static const char _HTML_CONN_TAIL[] PROGMEM =
      "</div>"
      "<div class='msg' id='c-msg'>Credentials saved. Testing connection and waiting for IP address...</div>"
      "<div class='msg'>Stay connected to this hotspot to see the assigned IP.</div>"
    "</div>"
    "<div id='v-ok' class='hide'>"
      "<div class='tick'>&#10003;</div>"
      "<h2>Connected to WiFi</h2>"
      "<div class='ssid' id='ok-ssid'></div>"
      "<div class='ip-box'>"
        "<div class='ip-label' id='ip-mode'>Assigned IP Address</div>"
        "<a class='ip-val' id='ip-link' href='#'>0.0.0.0</a><br>"
        "<button type='button' class='copy-btn' id='copy-btn' onclick='copyIP()'>Copy IP</button>"
        "<div class='mdns-row hide' id='mdns-row'>mDNS: <a id='mdns-link' href='#'></a></div>"
        "<div class='meta'>"
          "<span>Gateway: <b id='ok-gw'>-</b></span>"
          "<span>Signal: <b id='ok-rssi'>-</b></span>"
        "</div>"
      "</div>"
      "<div class='msg'>Device will restart in</div>"
      "<div id='count'>8</div>"
      "<div class='msg' id='ok-hint'>Reconnect your device to WiFi and open the IP above.</div>"
    "</div>"
    "<div id='v-fail' class='hide'>"
      "<div class='cross'>&#10007;</div>"
      "<h2 class='err-title'>Connection Failed</h2>"
      "<div class='ssid' id='f-ssid'></div>"
      "<div class='msg' id='f-reason' style='color:#ffb4b4;font-size:14px;'></div>"
      "<div class='msg'>Credentials were saved. You can fix them or restart anyway.</div>"
      "<button type='button' class='btn' onclick='location.href=\"/\"'>&#8592; Back to WiFi Setup</button>"
      "<button type='button' class='btn btn-sec' id='rst-btn' onclick='restartNow()'>Keep Saved &amp; Restart</button>"
    "</div>"
    "</div>"
    "<script>"
    "var assignedIP='';"
    "var failCount=0;"
    "var done=false;"
    "function esc(s){return String(s).replace(/[&<>\"']/g,function(c){"
        "return {'&':'&amp;','<':'&lt;','>':'&gt;','\"':'&quot;',\"'\":'&#39;'}[c];"
    "});}"
    "function showView(id){"
        "document.getElementById('v-conn').className=(id==='v-conn')?'':'hide';"
        "document.getElementById('v-ok').className=(id==='v-ok')?'':'hide';"
        "document.getElementById('v-fail').className=(id==='v-fail')?'':'hide';"
    "}"
    "function startCountdown(sec){"
        "var c=sec>0?sec:5;"
        "document.getElementById('count').textContent=c;"
        "var t=setInterval(function(){"
            "c--;"
            "if(c<=0){clearInterval(t);document.getElementById('count').textContent='Restarting...';return;}"
            "document.getElementById('count').textContent=c;"
        "},1000);"
    "}"
    "function copyIP(){"
        "if(!assignedIP)return;"
        "var ok=false;"
        "try{"
            "var ta=document.createElement('textarea');"
            "ta.value=assignedIP;ta.style.position='fixed';ta.style.opacity='0';"
            "document.body.appendChild(ta);ta.focus();ta.select();"
            "ok=document.execCommand('copy');"
            "document.body.removeChild(ta);"
        "}catch(e){}"
        "if(!ok&&navigator.clipboard){navigator.clipboard.writeText(assignedIP);}"
        "var b=document.getElementById('copy-btn');"
        "b.textContent='Copied!';"
        "setTimeout(function(){b.textContent='Copy IP';},1500);"
    "}"
    "function restartNow(){"
        "var b=document.getElementById('rst-btn');"
        "if(b){b.disabled=true;b.textContent='Restarting...';}"
        "var x=new XMLHttpRequest();"
        "x.open('POST','/restart',true);"
        "x.onload=function(){document.open();document.write(x.responseText);document.close();};"
        "x.send();"
    "}"
    "function poll(){"
        "if(done)return;"
        "var x=new XMLHttpRequest();"
        "x.open('GET','/status',true);"
        "x.timeout=4000;"
        "x.onload=function(){"
            "if(x.status!==200){retry();return;}"
            "failCount=0;"
            "try{var d=JSON.parse(x.responseText);}catch(e){retry();return;}"
            "if(d.state==='connected'){"
                "done=true;"
                "assignedIP=d.ip||'0.0.0.0';"
                "document.title='Connected - '+assignedIP;"
                "document.getElementById('ok-ssid').textContent='WiFi: '+(d.ssid||'');"
                "var lnk=document.getElementById('ip-link');"
                "lnk.textContent=assignedIP;"
                "lnk.href='http://'+assignedIP+'/';"
                "document.getElementById('ip-mode').textContent="
                    "d.static?'Static IP Address':'Assigned IP Address (DHCP)';"
                "if(d.mdns){"
                    "var mr=document.getElementById('mdns-row');"
                    "var ml=document.getElementById('mdns-link');"
                    "ml.textContent='http://'+d.mdns;"
                    "ml.href='http://'+d.mdns+'/';"
                    "mr.className='mdns-row';"
                "}"
                "document.getElementById('ok-gw').textContent=d.gateway||'-';"
                "document.getElementById('ok-rssi').textContent=(d.rssi!==undefined)?(d.rssi+' dBm'):'-';"
                "document.getElementById('ok-hint').innerHTML="
                    "'Reconnect to <b>'+esc(d.ssid||'')+'</b> and open <b>http://'+esc(assignedIP)+'</b>';"
                "showView('v-ok');"
                "startCountdown(d.restart||8);"
            "}else if(d.state==='failed'){"
                "done=true;"
                "document.title='Connection Failed';"
                "document.getElementById('f-ssid').textContent='WiFi: '+(d.ssid||'');"
                "document.getElementById('f-reason').textContent=d.reason||'Could not connect';"
                "showView('v-fail');"
            "}else{"
                "setTimeout(poll,1000);"
            "}"
        "};"
        "x.onerror=retry;"
        "x.ontimeout=retry;"
        "x.send();"
    "}"
    "function retry(){"
        "failCount++;"
        "if(failCount>25){"
            "done=true;"
            "document.getElementById('f-ssid').textContent=document.getElementById('c-ssid').textContent;"
            "document.getElementById('f-reason').textContent="
                "'Lost connection to setup hotspot. Device may have connected - check your router.';"
            "showView('v-fail');"
            "return;"
        "}"
        "setTimeout(poll,1000);"
    "}"
    "setTimeout(poll,800);"
    "</script></body></html>";

// ── Success Page ─────────────────────────────────────────────

static const char _HTML_SUCCESS_HEAD[] PROGMEM =
    "<!DOCTYPE html><html><head>"
    "<meta charset='UTF-8'>"
    "<meta name='viewport' content='width=device-width,initial-scale=1'>"
    "<title>Saved</title>"
    "<style>"
    "body{font-family:Arial,sans-serif;background:#1a1a2e;color:#eee;"
         "margin:0;padding:20px;text-align:center;}"
    ".card{background:#16213e;border-radius:10px;padding:30px;"
          "max-width:400px;margin:20px auto;}"
    "h2{color:#0f9b8e;}"
    ".tick{font-size:60px;color:#0f9b8e;}"
    ".ssid{color:#fff;font-size:18px;margin:15px 0;}"
    ".msg{color:#aaa;font-size:14px;}"
    "#count{color:#0f9b8e;font-size:24px;font-weight:bold;}"
    "</style></head><body>"
    "<div class='card'>"
    "<div class='tick'>&#10003;</div>"
    "<h2>Credentials Saved Successfully</h2>"
    "<div class='ssid'>WiFi: ";

static const char _HTML_SUCCESS_TAIL[] PROGMEM =
    "</div>"
    "<div class='msg'>Device will restart in</div>"
    "<div id='count'>5</div>"
    "<div class='msg'>seconds</div>"
    "</div>"
    "<script>"
    "var c=5;"
    "var t=setInterval(function(){"
        "c--;document.getElementById('count').innerHTML=c;"
        "if(c<=0)clearInterval(t);"
    "},1000);"
    "</script></body></html>";

// ─────────────────────────────────────────────────────────────
//  buildPortalPage()
// ─────────────────────────────────────────────────────────────

String PortalPages::buildPortalPage(const String& deviceName,
                                    const String& scanResults,
                                    const String& extraFieldsHtml)
{
    (void)scanResults;    // scan results are loaded asynchronously via /scan

    // Extract product prefix before last '-' for white-label title (e.g. "MySensor-FED282" -> "MySensor")
    int dashIdx = deviceName.lastIndexOf('-');
    String brand = (dashIdx > 0) ? deviceName.substring(0, dashIdx) : deviceName;
    String safeBrand  = escapeHtml(brand);
    String safeDevice = escapeHtml(deviceName);

    String html;
    html.reserve(5200 + extraFieldsHtml.length());   // pre-allocate to avoid fragmentation

    html  = FPSTR(_HTML_HEAD_TOP);
    html += safeBrand;
    html += FPSTR(_HTML_HEAD_CSS);
    html += safeBrand;
    html += FPSTR(_HTML_HEAD_DEVICE);
    html += safeDevice;
    html += FPSTR(_HTML_SCANNER);
    html += FPSTR(_HTML_WIFI1);
    html += FPSTR(_HTML_WIFI2);
    html += extraFieldsHtml;
    html += FPSTR(_HTML_SAVE_BTN);
    html += FPSTR(_HTML_JS);

    return html;
}

// ─────────────────────────────────────────────────────────────
//  buildCustomParamField()
// ─────────────────────────────────────────────────────────────

String PortalPages::buildCustomParamField(const char* id,
                                          const char* label,
                                          const char* value,
                                          const char* placeholder,
                                          uint8_t maxLen,
                                          bool isPassword)
{
    String safeId    = escapeHtml(String(id ? id : ""));
    String safeLabel = escapeHtml(String(label ? label : ""));
    String safeVal   = escapeHtml(String(value ? value : ""));
    String safePh    = escapeHtml(String(placeholder ? placeholder : ""));

    String html;
    html.reserve(256);

    html += F("<label>");
    html += safeLabel;
    html += F("</label>");

    if (isPassword)
    {
        String inputId = F("cp_");
        inputId += safeId;
        String eyeId = F("ce_");
        eyeId += safeId;

        html += F("<div class='pw-wrap'><input type='password' id='");
        html += inputId;
        html += F("' data-param='");
        html += safeId;
        html += F("' value=\"");
        html += safeVal;
        html += F("\" placeholder=\"");
        html += safePh;
        html += F("\" maxlength='");
        html += String((int)maxLen);
        html += F("' autocomplete='new-password'><button class='eye-btn' type='button' id='");
        html += eyeId;
        html += F("' onclick='togglePw(\"");
        html += inputId;
        html += F("\",\"");
        html += eyeId;
        html += F("\")'>&#128065;</button></div>");
    }
    else
    {
        html += F("<input type='text' data-param='");
        html += safeId;
        html += F("' value=\"");
        html += safeVal;
        html += F("\" placeholder=\"");
        html += safePh;
        html += F("\" maxlength='");
        html += String((int)maxLen);
        html += F("' autocomplete='off' spellcheck='false'>");
    }

    return html;
}

// ─────────────────────────────────────────────────────────────
//  buildStaticIPSection()
// ─────────────────────────────────────────────────────────────

String PortalPages::buildStaticIPSection(bool enabled,
                                         const String& ip,
                                         const String& gateway,
                                         const String& subnet,
                                         const String& dns)
{
    String html;
    html.reserve(640);

    html += F("<label class='chk-row'><input type='checkbox' id='use-static' "
              "onchange='toggleStatic()'");
    if (enabled) html += F(" checked");
    html += F("> Use Static IP (Optional)</label>");

    html += F("<div id='static-box' class='static-box");
    if (!enabled) html += F(" hide");
    html += F("'>");

    html += F("<label>Static IP</label><input type='text' id='sip' value=\"");
    html += escapeHtml(ip);
    html += F("\" placeholder='192.168.1.100' autocomplete='off'>");

    html += F("<label>Gateway</label><input type='text' id='sgw' value=\"");
    html += escapeHtml(gateway);
    html += F("\" placeholder='192.168.1.1' autocomplete='off'>");

    html += F("<label>Subnet Mask</label><input type='text' id='ssn' value=\"");
    html += escapeHtml(subnet.length() ? subnet : String(F("255.255.255.0")));
    html += F("\" placeholder='255.255.255.0' autocomplete='off'>");

    html += F("<label>DNS Server</label><input type='text' id='sdns' value=\"");
    html += escapeHtml(dns.length() ? dns : String(F("8.8.8.8")));
    html += F("\" placeholder='8.8.8.8' autocomplete='off'>");

    html += F("</div>");
    return html;
}

// ─────────────────────────────────────────────────────────────
//  buildScanResults()
//  Returns HTML rows for found networks — strongest first
// ─────────────────────────────────────────────────────────────

String PortalPages::buildScanResults(int n)
{
    if (n <= 0)
        return F("<div id='scan-status'>No networks found</div>");

    String html;
    html.reserve(512);

    // Sort by RSSI — strongest first using selection sort
    bool   used[20]       = {false};
    String seenSSIDs[20];
    int    seenCount      = 0;
    int    count          = (n > 20) ? 20 : n;

    for (int i = 0; i < count; i++)
    {
        int     best     = -1;
        int32_t bestRSSI = -999;

        for (int j = 0; j < count; j++)
        {
            if (!used[j] && WiFi.RSSI(j) > bestRSSI)
            {
                bestRSSI = WiFi.RSSI(j);
                best     = j;
            }
        }

        if (best < 0) break;
        used[best] = true;

        String ssid = WiFi.SSID(best);

        // Skip hidden / empty SSIDs
        if (ssid.length() == 0) continue;

        // Deduplicate mesh / multi-AP networks (keep strongest RSSI)
        bool duplicate = false;
        for (int k = 0; k < seenCount; k++)
        {
            if (seenSSIDs[k] == ssid)
            {
                duplicate = true;
                break;
            }
        }
        if (duplicate) continue;
        seenSSIDs[seenCount++] = ssid;

        int32_t rssi    = WiFi.RSSI(best);
        bool    secured = (WiFi.encryptionType(best) != SMARTWIFI_ENC_OPEN);

        // Signal bars — CSS based
        int bars = 1;
        if      (rssi >= -60) bars = 4;
        else if (rssi >= -70) bars = 3;
        else if (rssi >= -80) bars = 2;

        // Build bar HTML
        String barsHtml = F("<div class='bars'>");
        for (int b = 1; b <= 4; b++)
        {
            barsHtml += F("<div class='bar b");
            barsHtml += String(b);
            if (b <= bars) barsHtml += F(" on");
            barsHtml += F("'></div>");
        }
        barsHtml += F("</div>");

        // Lock icon
        String lockHtml = secured
            ? F("<span class='lock'>&#128274;</span>")
            : F("");

        String safeSSID = escapeHtml(ssid);

        // Row — use data-ssid attribute so special characters are always safe
        html += F("<div class='net-row' data-ssid=\"");
        html += safeSSID;
        html += F("\" onclick='selectNet(this.dataset.ssid)'><div class='net-left'>");
        html += barsHtml;
        html += lockHtml;
        html += F("<span class='net-ssid'>");
        html += safeSSID;
        html += F("</span></div>");
        html += F("<span class='net-rssi'>");
        html += String(rssi);
        html += F(" dBm</span></div>");
    }

    if (seenCount == 0)
        return F("<div id='scan-status'>No networks found</div>");

    return html;
}

// ─────────────────────────────────────────────────────────────
//  buildConnectingPage()
// ─────────────────────────────────────────────────────────────

String PortalPages::buildConnectingPage(const String& ssid)
{
    String html;
    html.reserve(4600);

    html  = FPSTR(_HTML_CONN_HEAD);
    html += escapeHtml(ssid);
    html += FPSTR(_HTML_CONN_TAIL);

    return html;
}

// ─────────────────────────────────────────────────────────────
//  buildSuccessPage()
// ─────────────────────────────────────────────────────────────

String PortalPages::buildSuccessPage(const String& ssid,
                                     const String& ip)
{
    String html;
    html.reserve(768);

    html  = FPSTR(_HTML_SUCCESS_HEAD);
    html += escapeHtml(ssid);
    if (ip.length() > 0 && ip != F("0.0.0.0"))
    {
        html += F("</div><div class='ssid' style='color:#0f9b8e;font-weight:bold;'>IP: ");
        html += escapeHtml(ip);
    }
    html += FPSTR(_HTML_SUCCESS_TAIL);

    return html;
}
