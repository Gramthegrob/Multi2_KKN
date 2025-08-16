/*
  Kontroler Perangkap Cahaya untuk ESP8266 (WEMOS D1 mini)
  - Membuat hotspot Wi-Fi dan antarmuka web
  - LDR pada A0, Relay pada D1
  - Kontrol manual: Otomatis/Hidup/Mati
  - Dukungan PWA (Progressive Web App) - dapat dipasang!
  - FITUR BARU: Smart footer - muncul hanya saat scroll ke bawah
  
  KKN-T TIM 28 Universitas Diponegoro
  Penulis: Gramthegrob
  Tanggal: 2025-08-10
  Versi: 3.1 (Smart Footer)
*/

#include <ESP8266WiFi.h>
#include <ESP8266WebServer.h>

// ======================= Konfigurasi =======================
const char* AP_SSID     = "Perangkap-Cahaya-AP";
const char* AP_PASSWORD = "kknt12345";

// Penetapan pin untuk ESP8266/WEMOS D1 mini
const int     PIN_LDR          = A0;     // Pin analog untuk LDR
const uint8_t PIN_RELAY        = D1;     // Pin digital untuk relay (GPIO5)
const bool    RELAY_ACTIVE_LOW = true;   // true = LOW mengaktifkan relay

// Pengaturan
int THRESHOLD = 600;                     // Ambang batas kegelapan (0-1023) - fixed value
const int HYSTERESIS = 20;               // Mencegah relay bergetar
const uint32_t SAMPLE_INTERVAL_MS = 100; // Interval pembacaan LDR

// =============================================================

ESP8266WebServer server(80);

// Mode kontrol
enum ControlMode : uint8_t { MODE_AUTO = 0, MODE_ON = 1, MODE_OFF = 2 };
ControlMode controlMode = MODE_AUTO;

// Variabel status
float ldrAvg = -1.0f;
int   ldrRaw = 0;
bool  isDark = false;
bool  relayOn = false;
uint32_t lastSampleMs = 0;

// Manifest PWA (JSON)
const char MANIFEST_JSON[] PROGMEM = R"JSON({
  "name": "Kontroler Perangkap Cahaya - KKN-T TIM 28 UNDIP",
  "short_name": "Perangkap Cahaya",
  "description": "Kontrol perangkat perangkap cahaya ESP8266 - KKN-T TIM 28 Universitas Diponegoro",
  "start_url": "/",
  "display": "standalone",
  "background_color": "#1e293b",
  "theme_color": "#2563eb",
  "orientation": "portrait",
  "scope": "/",
  "lang": "id",
  "categories": ["utilities", "productivity"],
  "icons": [
    {
      "src": "data:image/svg+xml,%3Csvg xmlns='http://www.w3.org/2000/svg' viewBox='0 0 100 100'%3E%3Ccircle cx='50' cy='50' r='45' fill='%232563eb'/%3E%3Cpath d='M30 35h40v5H30zm0 10h40v5H30zm0 10h40v5H30z' fill='white'/%3E%3Ccircle cx='50' cy='70' r='8' fill='%23fbbf24'/%3E%3C/svg%3E",
      "sizes": "192x192",
      "type": "image/svg+xml",
      "purpose": "any maskable"
    },
    {
      "src": "data:image/svg+xml,%3Csvg xmlns='http://www.w3.org/2000/svg' viewBox='0 0 100 100'%3E%3Ccircle cx='50' cy='50' r='45' fill='%232563eb'/%3E%3Cpath d='M30 35h40v5H30zm0 10h40v5H30zm0 10h40v5H30z' fill='white'/%3E%3Ccircle cx='50' cy='70' r='8' fill='%23fbbf24'/%3E%3C/svg%3E",
      "sizes": "512x512",
      "type": "image/svg+xml",
      "purpose": "any maskable"
    }
  ]
})JSON";

// Service Worker untuk PWA
const char SERVICE_WORKER_JS[] PROGMEM = R"JS(const CACHE_NAME = 'perangkap-cahaya-v3';
const urlsToCache = [
  '/',
  '/manifest.json'
];

self.addEventListener('install', event => {
  event.waitUntil(
    caches.open(CACHE_NAME)
      .then(cache => {
        console.log('Cache dibuka');
        return cache.addAll(urlsToCache);
      })
  );
});

self.addEventListener('fetch', event => {
  event.respondWith(
    caches.match(event.request)
      .then(response => {
        if (response) {
          return response;
        }
        return fetch(event.request);
      }
    )
  );
});

self.addEventListener('activate', event => {
  event.waitUntil(
    caches.keys().then(cacheNames => {
      return Promise.all(
        cacheNames.map(cacheName => {
          if (cacheName !== CACHE_NAME) {
            console.log('Menghapus cache lama:', cacheName);
            return caches.delete(cacheName);
          }
        })
      );
    })
  );
});)JS";

// Antarmuka Web dengan smart footer
const char INDEX_HTML[] PROGMEM = R"HTML(<!doctype html>
<html lang="id">
<head>
<meta charset="utf-8">
<meta name="viewport" content="width=device-width,initial-scale=1">
<title>Kontroler Perangkap Cahaya - KKN-T TIM 28 UNDIP</title>
<link rel="manifest" href="/manifest.json">
<meta name="theme-color" content="#2563eb">
<meta name="apple-mobile-web-app-capable" content="yes">
<meta name="apple-mobile-web-app-status-bar-style" content="default">
<meta name="apple-mobile-web-app-title" content="Perangkap Cahaya">
<link rel="apple-touch-icon" href="data:image/svg+xml,%3Csvg xmlns='http://www.w3.org/2000/svg' viewBox='0 0 100 100'%3E%3Ccircle cx='50' cy='50' r='45' fill='%232563eb'/%3E%3Cpath d='M30 35h40v5H30zm0 10h40v5H30zm0 10h40v5H30z' fill='white'/%3E%3Ccircle cx='50' cy='70' r='8' fill='%23fbbf24'/%3E%3C/svg%3E">
<style>
  :root { 
    color-scheme: light dark;
    --primary: #2563eb;
    --primary-dark: #1d4ed8;
    --undip-blue: #003f7f;
    --undip-gold: #ffd700;
    --success: #059669;
    --warning: #d97706;
    --danger: #dc2626;
    --gray-50: #f9fafb;
    --gray-100: #f3f4f6;
    --gray-200: #e5e7eb;
    --gray-300: #d1d5db;
    --gray-400: #9ca3af;
    --gray-500: #6b7280;
    --gray-600: #4b5563;
    --gray-700: #374151;
    --gray-800: #1f2937;
    --gray-900: #111827;
    --shadow-sm: 0 1px 2px 0 rgb(0 0 0 / 0.05);
    --shadow: 0 1px 3px 0 rgb(0 0 0 / 0.1), 0 1px 2px -1px rgb(0 0 0 / 0.1);
    --shadow-lg: 0 10px 15px -3px rgb(0 0 0 / 0.1), 0 4px 6px -4px rgb(0 0 0 / 0.1);
    --footer-height: 60px;
  }
  
  * { box-sizing: border-box; }
  
  html, body {
    height: 100%;
    margin: 0;
    padding: 0;
  }
  
  body { 
    font-family: -apple-system, BlinkMacSystemFont, 'Segoe UI', Roboto, 'Helvetica Neue', Arial, sans-serif;
    background: linear-gradient(135deg, var(--gray-50) 0%, var(--gray-100) 100%);
    color: var(--gray-800);
    padding: 1.5rem;
    min-height: 100vh;
  }
  
  .container {
    max-width: 900px;
    margin: 0 auto;
    min-height: calc(100vh - 3rem); /* Adjust for body padding */
  }

  .undip-header {
    background: linear-gradient(135deg, var(--undip-blue) 0%, var(--primary) 100%);
    color: white;
    padding: 1.5rem;
    border-radius: 1rem;
    margin-bottom: 1.5rem;
    text-align: center;
    box-shadow: var(--shadow-lg);
  }

  .undip-logo {
    font-size: 1.5rem;
    font-weight: 800;
    margin-bottom: 0.5rem;
    color: var(--undip-gold);
  }

  .undip-subtitle {
    font-size: 0.9rem;
    opacity: 0.9;
    margin-bottom: 1rem;
  }
  
  .header {
    text-align: center;
    margin-bottom: 2rem;
  }
  
  .header h1 { 
    font-size: 2.5rem;
    font-weight: 700;
    margin: 0 0 0.5rem 0;
    background: linear-gradient(135deg, var(--undip-blue) 0%, var(--primary) 100%);
    -webkit-background-clip: text;
    -webkit-text-fill-color: transparent;
    background-clip: text;
  }
  
  .header .subtitle {
    color: var(--gray-600);
    font-size: 1.1rem;
    display: flex;
    align-items: center;
    justify-content: center;
    gap: 0.5rem;
  }
  
  .status-icon {
    width: 12px;
    height: 12px;
    border-radius: 50%;
    background: var(--success);
    animation: pulse 2s infinite;
  }
  
  .install-banner {
    background: linear-gradient(135deg, var(--undip-blue) 0%, var(--primary) 100%);
    color: white;
    padding: 1rem;
    border-radius: 1rem;
    margin-bottom: 1.5rem;
    display: none;
    align-items: center;
    gap: 1rem;
  }
  
  .install-banner.show {
    display: flex;
  }
  
  .install-text {
    flex: 1;
  }
  
  .install-btn {
    background: rgba(255, 255, 255, 0.2);
    border: 1px solid rgba(255, 255, 255, 0.3);
    color: white;
    padding: 0.5rem 1rem;
    border-radius: 0.5rem;
    cursor: pointer;
    font-weight: 500;
    transition: all 0.3s ease;
  }
  
  .install-btn:hover {
    background: rgba(255, 255, 255, 0.3);
    transform: scale(1.05);
  }
  
  @keyframes pulse {
    0%, 100% { opacity: 1; }
    50% { opacity: 0.5; }
  }
  
  @keyframes fadeIn {
    from { opacity: 0; transform: translateY(10px); }
    to { opacity: 1; transform: translateY(0); }
  }
  
  @keyframes scaleIn {
    from { transform: scale(0.95); opacity: 0; }
    to { transform: scale(1); opacity: 1; }
  }
  
  @keyframes slideIn {
    from { transform: translateX(-10px); opacity: 0; }
    to { transform: translateX(0); opacity: 1; }
  }
  
  @keyframes slideUp {
    from { transform: translateY(100%); opacity: 0; }
    to { transform: translateY(0); opacity: 1; }
  }
  
  @keyframes slideDown {
    from { transform: translateY(0); opacity: 1; }
    to { transform: translateY(100%); opacity: 0; }
  }
  
  .card { 
    background: white;
    border-radius: 1rem;
    padding: 2rem;
    box-shadow: var(--shadow-lg);
    margin-bottom: 1.5rem;
    border: 1px solid var(--gray-200);
    animation: fadeIn 0.6s ease-out;
  }
  
  .card-title {
    font-size: 1.25rem;
    font-weight: 600;
    margin-bottom: 1.5rem;
    color: var(--gray-800);
    display: flex;
    align-items: center;
    gap: 0.5rem;
  }
  
  .card-icon {
    width: 24px;
    height: 24px;
    background: var(--undip-blue);
    border-radius: 6px;
    display: flex;
    align-items: center;
    justify-content: center;
    color: white;
    font-size: 14px;
    font-weight: bold;
  }
  
  .grid {
    display: grid;
    gap: 1.5rem;
  }
  
  .grid-2 {
    grid-template-columns: repeat(auto-fit, minmax(350px, 1fr));
  }
  
  .metric-row {
    display: flex;
    justify-content: space-between;
    align-items: center;
    padding: 1rem;
    background: var(--gray-50);
    border-radius: 0.75rem;
    border: 1px solid var(--gray-200);
    transition: all 0.3s ease;
    animation: slideIn 0.5s ease-out;
  }
  
  .metric-row:hover {
    background: var(--gray-100);
    transform: translateY(-2px);
    box-shadow: var(--shadow);
  }
  
  .metric-label {
    font-weight: 500;
    color: var(--gray-700);
    font-size: 0.95rem;
  }
  
  .metric-value {
    font-weight: 600;
    font-size: 1.1rem;
  }
  
  .badge { 
    display: inline-flex;
    align-items: center;
    gap: 0.5rem;
    border-radius: 9999px;
    padding: 0.5rem 1rem;
    font-weight: 600;
    font-size: 0.875rem;
    text-transform: uppercase;
    letter-spacing: 0.025em;
    transition: all 0.3s ease;
  }
  
  .badge-success { 
    background: var(--success);
    color: white;
  }
  
  .badge-warning {
    background: var(--warning);
    color: white;
  }
  
  .badge-danger {
    background: var(--danger);
    color: white;
  }
  
  .badge-secondary { 
    background: var(--gray-500);
    color: white;
  }
  
  .badge::before {
    content: '';
    width: 8px;
    height: 8px;
    border-radius: 50%;
    background: currentColor;
    opacity: 0.8;
    animation: pulse 2s infinite;
  }
  
  .control-group {
    margin-bottom: 1.5rem;
    animation: scaleIn 0.6s ease-out;
  }
  
  .control-label {
    display: block;
    font-weight: 500;
    color: var(--gray-700);
    margin-bottom: 1rem;
    font-size: 1rem;
  }
  
  /* Animated Toggle Buttons */
  .toggle-container {
    position: relative;
    display: flex;
    background: var(--gray-100);
    border-radius: 1rem;
    padding: 0.25rem;
    border: 1px solid var(--gray-200);
    box-shadow: inset 0 2px 4px 0 rgb(0 0 0 / 0.06);
    overflow: hidden;
  }
  
  .toggle-background {
    position: absolute;
    top: 0.25rem;
    bottom: 0.25rem;
    left: 0.25rem;
    width: calc(33.333% - 0.125rem);
    background: linear-gradient(135deg, var(--success) 0%, #047857 100%);
    border-radius: 0.75rem;
    transition: all 0.4s cubic-bezier(0.4, 0, 0.2, 1);
    box-shadow: 0 4px 12px 0 rgb(0 0 0 / 0.15);
    z-index: 1;
  }
  
  .toggle-background.mode-on {
    left: calc(33.333% + 0.125rem);
    background: linear-gradient(135deg, var(--warning) 0%, #b45309 100%);
  }
  
  .toggle-background.mode-off {
    left: calc(66.666% + 0.125rem);
    background: linear-gradient(135deg, var(--danger) 0%, #b91c1c 100%);
  }
  
  .toggle-btn {
    flex: 1;
    border: none;
    padding: 1rem 1.5rem;
    background: transparent;
    color: var(--gray-600);
    cursor: pointer;
    font-weight: 500;
    transition: all 0.3s ease;
    position: relative;
    z-index: 2;
    border-radius: 0.75rem;
    font-size: 0.95rem;
    text-align: center;
    transform: scale(1);
  }
  
  .toggle-btn:hover {
    color: var(--gray-800);
    transform: scale(1.02);
  }
  
  .toggle-btn.active {
    color: white;
    font-weight: 600;
    text-shadow: 0 1px 2px rgb(0 0 0 / 0.3);
    transform: scale(1.05);
  }
  
  .toggle-btn:active {
    transform: scale(0.98);
  }
  
  /* Status Indicator dengan animasi */
  .status-indicator {
    text-align: center;
    margin-top: 1.5rem;
    padding: 1rem;
    border-radius: 0.75rem;
    font-weight: 600;
    font-size: 1.1rem;
    transition: all 0.4s ease;
    border: 2px solid transparent;
    position: relative;
    overflow: hidden;
  }
  
  .status-indicator::before {
    content: '';
    position: absolute;
    top: 0;
    left: -100%;
    width: 100%;
    height: 100%;
    background: linear-gradient(90deg, transparent, rgba(255,255,255,0.3), transparent);
    transition: left 0.6s ease;
  }
  
  .status-indicator.changing::before {
    left: 100%;
  }
  
  .status-indicator.auto {
    background: linear-gradient(135deg, var(--success) 0%, #047857 100%);
    color: white;
    border-color: var(--success);
    box-shadow: 0 4px 12px 0 rgb(5 150 105 / 0.3);
  }
  
  .status-indicator.on {
    background: linear-gradient(135deg, var(--warning) 0%, #b45309 100%);
    color: white;
    border-color: var(--warning);
    box-shadow: 0 4px 12px 0 rgb(217 119 6 / 0.3);
  }
  
  .status-indicator.off {
    background: linear-gradient(135deg, var(--danger) 0%, #b91c1c 100%);
    color: white;
    border-color: var(--danger);
    box-shadow: 0 4px 12px 0 rgb(220 38 38 / 0.3);
  }
  
  .progress-bar {
    width: 100%;
    height: 6px;
    background: var(--gray-200);
    border-radius: 3px;
    overflow: hidden;
    margin-top: 0.5rem;
  }
  
  .progress-fill {
    height: 100%;
    background: linear-gradient(90deg, var(--undip-blue) 0%, var(--primary) 100%);
    border-radius: 3px;
    transition: width 0.6s cubic-bezier(0.4, 0, 0.2, 1);
  }

  /* Smart Footer - Hidden by default */
  .footer {
    position: fixed;
    bottom: 0;
    left: 0;
    right: 0;
    height: var(--footer-height);
    background: linear-gradient(135deg, var(--undip-blue) 0%, var(--primary) 100%);
    color: white;
    display: flex;
    align-items: center;
    justify-content: center;
    flex-direction: column;
    z-index: 1000;
    box-shadow: 0 -4px 12px 0 rgb(0 0 0 / 0.15);
    backdrop-filter: blur(10px);
    -webkit-backdrop-filter: blur(10px);
    transform: translateY(100%);
    opacity: 0;
    transition: all 0.4s cubic-bezier(0.4, 0, 0.2, 1);
    pointer-events: none;
  }

  .footer.visible {
    transform: translateY(0);
    opacity: 1;
    pointer-events: auto;
    animation: slideUp 0.4s cubic-bezier(0.4, 0, 0.2, 1);
  }

  .footer.hidden {
    animation: slideDown 0.4s cubic-bezier(0.4, 0, 0.2, 1);
  }

  .footer-logo {
    font-size: 0.8rem;
    font-weight: 700;
    color: var(--undip-gold);
    margin-bottom: 0.2rem;
    text-align: center;
    line-height: 1.1;
  }

  .footer-text {
    color: rgba(255, 255, 255, 0.8);
    font-size: 0.65rem;
    text-align: center;
  }
  
  /* Scroll indicator for footer */
  .scroll-indicator {
    position: fixed;
    bottom: 1rem;
    right: 1rem;
    width: 50px;
    height: 50px;
    background: var(--undip-blue);
    border-radius: 50%;
    display: flex;
    align-items: center;
    justify-content: center;
    color: white;
    font-size: 1.2rem;
    box-shadow: var(--shadow-lg);
    transition: all 0.3s ease;
    cursor: pointer;
    z-index: 999;
    opacity: 0;
    transform: scale(0.8);
    pointer-events: none;
  }
  
  .scroll-indicator.visible {
    opacity: 1;
    transform: scale(1);
    pointer-events: auto;
  }
  
  .scroll-indicator:hover {
    transform: scale(1.1);
    background: var(--primary);
  }
  
  .scroll-indicator::before {
    content: '↓';
    animation: bounce 2s infinite;
  }
  
  @keyframes bounce {
    0%, 20%, 50%, 80%, 100% {
      transform: translateY(0);
    }
    40% {
      transform: translateY(-5px);
    }
    60% {
      transform: translateY(-3px);
    }
  }
  
  @media (max-width: 768px) {
    body { padding: 1rem; }
    .card { padding: 1.5rem; }
    .header h1 { font-size: 2rem; }
    .toggle-btn { 
      padding: 0.875rem 1rem; 
      font-size: 0.9rem;
    }
    .footer-logo {
      font-size: 0.8rem;
    }
    .footer-text {
      font-size: 0.7rem;
    }
    .scroll-indicator {
      width: 45px;
      height: 45px;
      font-size: 1rem;
    }
  }
  
  @media (prefers-color-scheme: dark) {
    :root {
      --gray-50: #1f2937;
      --gray-100: #374151;
      --gray-200: #4b5563;
      --gray-300: #6b7280;
      --gray-400: #9ca3af;
      --gray-500: #d1d5db;
      --gray-600: #e5e7eb;
      --gray-700: #f3f4f6;
      --gray-800: #f9fafb;
      --gray-900: #ffffff;
    }
    
    body {
      background: linear-gradient(135deg, #0f172a 0%, #1e293b 100%);
      color: var(--gray-800);
    }
    
    .card {
      background: #1e293b;
      border-color: #334155;
    }
  }
</style>
</head>
<body>
  <div class="container">
    <div class="undip-header">
      <div class="undip-logo">KKN-T TIM 28 UNIVERSITAS DIPONEGORO 2025</div>
      <div class="undip-subtitle">Kuliah Kerja Nyata Tematik - Fakultas Teknik</div>
      <div style="font-size: 0.8rem; opacity: 0.8;">Inovasi Teknologi untuk Masyarakat</div>
    </div>

    <div class="install-banner" id="installBanner">
      <div class="install-text">
        <strong>Pasang Aplikasi Kontroler Perangkap Cahaya</strong><br>
        Tambahkan aplikasi ini ke layar utama untuk akses mudah!
      </div>
      <button class="install-btn" id="installBtn">Pasang</button>
      <button class="install-btn" id="dismissBtn">×</button>
    </div>

    <div class="header">
      <h1>Smart Light Trap</h1>
      <div class="subtitle">
        <div class="status-icon"></div>
        online
      </div>
    </div>

    <div class="grid grid-2">
      <!-- Kartu Status -->
      <div class="card">
        <div class="card-title">
          <div class="card-icon">S</div>
          Status Sistem
        </div>
        <div class="grid">
          <div class="metric-row">
            <div class="metric-label">Sensor Cahaya (Mentah)</div>
            <div class="metric-value"><span id="ldr_raw">-</span> / 1023</div>
          </div>
          <div class="metric-row">
            <div class="metric-label">Sensor Cahaya (Rata-rata)</div>
            <div class="metric-value"><span id="ldr_avg">-</span></div>
          </div>
          <div class="metric-row">
            <div class="metric-label">Progress Saat Ini</div>
            <div style="flex: 1; margin-left: 1rem;">
              <div class="progress-bar">
                <div class="progress-fill" id="ldr_progress" style="width: 0%"></div>
              </div>
            </div>
          </div>
          <div class="metric-row">
            <div class="metric-label">Kondisi Lingkungan</div>
            <div><span id="dark_badge" class="badge badge-secondary">Tidak Diketahui</span></div>
          </div>
          <div class="metric-row">
            <div class="metric-label">Perangkap Cahaya</div>
            <div><span id="relay_badge" class="badge badge-secondary">Tidak Diketahui</span></div>
          </div>
        </div>
      </div>

      <!-- Kartu Kontrol -->
      <div class="card">
        <div class="card-title">
          <div class="card-icon">K</div>
          Panel Kontrol
        </div>
        <div class="control-group">
          <label class="control-label">Mode Operasi</label>
          <div class="toggle-container">
            <div class="toggle-background" id="toggleBackground"></div>
            <button class="toggle-btn active" id="btnAuto" data-mode="auto">Otomatis</button>
            <button class="toggle-btn" id="btnOn" data-mode="on">Hidup</button>
            <button class="toggle-btn" id="btnOff" data-mode="off">Mati</button>
          </div>
          <div class="status-indicator auto" id="statusIndicator">Mode: Otomatis</div>
        </div>
      </div>
    </div>
  </div>

  <!-- Scroll Indicator -->
  <div class="scroll-indicator" id="scrollIndicator"></div>

  <!-- Smart Footer -->
  <div class="footer" id="smartFooter">
    <div class="footer-logo">KKN-T TIM 28 UNIVERSITAS DIPONEGORO</div>
    <div class="footer-text">@Universitas Diponegoro 2025</div>
  </div>

<script>
const $ = id => document.getElementById(id);

// Smart Footer Logic
let lastScrollTop = 0;
let isFooterVisible = false;
let scrollThreshold = 100; // Minimum scroll distance to trigger footer

function handleScroll() {
  const scrollTop = window.pageYOffset || document.documentElement.scrollTop;
  const scrollHeight = document.documentElement.scrollHeight;
  const clientHeight = document.documentElement.clientHeight;
  const scrollPercent = (scrollTop / (scrollHeight - clientHeight)) * 100;
  
  const footer = $('smartFooter');
  const scrollIndicator = $('scrollIndicator');
  
  // Show footer when scrolled more than 70% or near bottom
  const shouldShowFooter = scrollPercent > 70 || (scrollHeight - scrollTop - clientHeight) < 50;
  
  // Show scroll indicator when content is scrollable and not at bottom
  const shouldShowIndicator = scrollHeight > clientHeight && scrollPercent < 90;
  
  if (shouldShowFooter && !isFooterVisible) {
    isFooterVisible = true;
    footer.classList.remove('hidden');
    footer.classList.add('visible');
  } else if (!shouldShowFooter && isFooterVisible) {
    isFooterVisible = false;
    footer.classList.remove('visible');
    footer.classList.add('hidden');
    setTimeout(() => {
      footer.classList.remove('hidden');
    }, 400);
  }
  
  // Handle scroll indicator
  if (shouldShowIndicator) {
    scrollIndicator.classList.add('visible');
  } else {
    scrollIndicator.classList.remove('visible');
  }
  
  lastScrollTop = scrollTop;
}

// Scroll to bottom when indicator is clicked
$('scrollIndicator').addEventListener('click', () => {
  window.scrollTo({
    top: document.documentElement.scrollHeight,
    behavior: 'smooth'
  });
});

// Throttled scroll event
let scrollTimeout;
window.addEventListener('scroll', () => {
  if (scrollTimeout) {
    clearTimeout(scrollTimeout);
  }
  scrollTimeout = setTimeout(handleScroll, 16); // ~60fps
});

// Initial check
setTimeout(handleScroll, 100);

// Fungsi instalasi PWA
let deferredPrompt;
const installBanner = $('installBanner');
const installBtn = $('installBtn');
const dismissBtn = $('dismissBtn');

window.addEventListener('beforeinstallprompt', (e) => {
  e.preventDefault();
  deferredPrompt = e;
  installBanner.classList.add('show');
});

installBtn.addEventListener('click', async () => {
  if (deferredPrompt) {
    deferredPrompt.prompt();
    const { outcome } = await deferredPrompt.userChoice;
    if (outcome === 'accepted') {
      installBanner.classList.remove('show');
    }
    deferredPrompt = null;
  }
});

dismissBtn.addEventListener('click', () => {
  installBanner.classList.remove('show');
});

// Registrasi service worker
if ('serviceWorker' in navigator) {
  window.addEventListener('load', () => {
    navigator.serviceWorker.register('/sw.js')
      .then(registration => {
        console.log('SW terdaftar: ', registration);
      })
      .catch(registrationError => {
        console.log('Registrasi SW gagal: ', registrationError);
      });
  });
}

function updateBadge(elm, state, text, type = 'secondary') {
  const badgeTypes = {
    'success': 'badge-success',
    'warning': 'badge-warning', 
    'danger': 'badge-danger',
    'secondary': 'badge-secondary'
  };
  
  elm.className = `badge ${badgeTypes[type] || 'badge-secondary'}`;
  elm.textContent = text;
}

function setActiveMode(mode) {
  const buttons = ['btnAuto', 'btnOn', 'btnOff'];
  const toggleBackground = $('toggleBackground');
  const statusIndicator = $('statusIndicator');
  
  // Trigger changing animation
  statusIndicator.classList.add('changing');
  setTimeout(() => statusIndicator.classList.remove('changing'), 600);
  
  // Remove active class from all buttons
  buttons.forEach(id => $(id).classList.remove('active'));
  
  let text = '';
  let statusClass = '';
  
  switch(mode) {
    case 'auto':
      $('btnAuto').classList.add('active');
      toggleBackground.className = 'toggle-background';
      text = 'Mode: Otomatis';
      statusClass = 'status-indicator auto';
      break;
    case 'on':
      $('btnOn').classList.add('active');
      toggleBackground.className = 'toggle-background mode-on';
      text = 'Mode: Hidup';
      statusClass = 'status-indicator on';
      break;
    case 'off':
      $('btnOff').classList.add('active');
      toggleBackground.className = 'toggle-background mode-off';
      text = 'Mode: Mati';
      statusClass = 'status-indicator off';
      break;
  }
  
  setTimeout(() => {
    statusIndicator.textContent = text;
    statusIndicator.className = statusClass;
  }, 200);
}

function updateProgress(value, max = 1023) {
  const percentage = (value / max) * 100;
  $("ldr_progress").style.width = percentage + "%";
}

async function fetchState() {
  try {
    const r = await fetch("/api/state");
    const j = await r.json();
    
    $("ldr_raw").textContent = j.ldr_raw;
    $("ldr_avg").textContent = j.ldr_avg;
    
    updateProgress(j.ldr_avg || j.ldr_raw);
    setActiveMode(j.mode);
    
    // Update badge lingkungan
    if (j.is_dark) {
      updateBadge($("dark_badge"), true, "Gelap", "warning");
    } else {
      updateBadge($("dark_badge"), false, "Terang", "success");
    }
    
    // Update badge relay
    if (j.relay_on) {
      updateBadge($("relay_badge"), true, "Aktif", "success");
    } else {
      updateBadge($("relay_badge"), false, "Tidak Aktif", "secondary");
    }
    
  } catch (e) {
    console.error('Gagal mengambil status:', e);
  }
}

async function setMode(mode) {
  try {
    await fetch("/api/control", {
      method: "POST",
      headers: { "Content-Type": "application/x-www-form-urlencoded" },
      body: "mode=" + mode
    });
    // Don't fetch state immediately, let the animation play
    setTimeout(() => fetchState(), 300);
  } catch (e) {
    console.error('Gagal mengatur mode:', e);
  }
}

// Event listeners untuk toggle buttons
$('btnAuto').addEventListener('click', () => {
  setActiveMode('auto');
  setMode('auto');
});

$('btnOn').addEventListener('click', () => {
  setActiveMode('on');
  setMode('on');
});

$('btnOff').addEventListener('click', () => {
  setActiveMode('off');
  setMode('off');
});

// Inisialisasi
fetchState();
setInterval(fetchState, 2000); // Kurangi frequency untuk memberikan ruang animasi
</script>
</body>
</html>)HTML";

void setRelay(bool on) {
  relayOn = on;
  digitalWrite(PIN_RELAY, RELAY_ACTIVE_LOW ? (on ? LOW : HIGH) : (on ? HIGH : LOW));
}

const char* modeToString(ControlMode m) {
  switch (m) {
    case MODE_AUTO: return "auto";
    case MODE_ON:   return "on";
    case MODE_OFF:  return "off";
    default:        return "auto";
  }
}

void applyControlLogic() {
  bool desired = false;
  if (controlMode == MODE_AUTO) {
    desired = isDark;
  } else if (controlMode == MODE_ON) {
    desired = true;
  } else {
    desired = false;
  }
  
  if (desired != relayOn) {
    setRelay(desired);
    Serial.printf("Relay: %s (mode=%s, gelap=%d, ldr=%.1f)\n", 
                  relayOn ? "HIDUP" : "MATI", modeToString(controlMode), isDark, ldrAvg);
  }
}

void handleRoot() {
  server.send_P(200, "text/html", INDEX_HTML);
}

void handleManifest() {
  server.send_P(200, "application/json", MANIFEST_JSON);
}

void handleServiceWorker() {
  server.send_P(200, "application/javascript", SERVICE_WORKER_JS);
}

void handleApiState() {
  int ldrAvgInt = (int)round(ldrAvg < 0 ? ldrRaw : ldrAvg);
  String json = "{";
  json += "\"ldr_raw\":" + String(ldrRaw) + ",";
  json += "\"ldr_avg\":" + String(ldrAvgInt) + ",";
  json += "\"is_dark\":" + String(isDark ? "true" : "false") + ",";
  json += "\"relay_on\":" + String(relayOn ? "true" : "false") + ",";
  json += "\"mode\":\"" + String(modeToString(controlMode)) + "\"";
  json += "}";
  server.send(200, "application/json", json);
}

void handleApiControl() {
  if (server.hasArg("mode")) {
    String m = server.arg("mode");
    m.toLowerCase();
    if (m == "auto") controlMode = MODE_AUTO;
    else if (m == "on") controlMode = MODE_ON;
    else if (m == "off") controlMode = MODE_OFF;
    
    Serial.printf("Mode diubah ke: %s\n", modeToString(controlMode));
    applyControlLogic();
  }
  server.send(200, "application/json", "{\"ok\":true}");
}

void setup() {
  pinMode(PIN_RELAY, OUTPUT);
  setRelay(false);
  
  Serial.begin(115200);
  delay(100);
  Serial.println("\n=== Kontroler Perangkap Cahaya v3.1 ===");
  Serial.println("KKN-T TIM 28 UNIVERSITAS DIPONEGORO");
  Serial.println("FITUR BARU: Smart footer - muncul saat scroll!");
  Serial.println("Progressive Web App - Dapat dipasang!");
  
  // Mulai Access Point Wi-Fi
  WiFi.mode(WIFI_AP);
  bool apOk = WiFi.softAP(AP_SSID, AP_PASSWORD);
  
  Serial.printf("AP: %s\n", apOk ? "Dimulai" : "GAGAL");
  Serial.printf("SSID: %s\n", AP_SSID);
  Serial.printf("Password: %s\n", AP_PASSWORD);
  Serial.printf("IP: %s\n", WiFi.softAPIP().toString().c_str());
  Serial.println("Buka: http://192.168.4.1");
  Serial.println("Pasang sebagai PWA untuk akses offline!");
  Serial.println();
  Serial.println("LOGIKA YANG DIKOREKSI:");
  Serial.println("- Nilai LDR tinggi (gelap) = Perangkap HIDUP");
  Serial.println("- Nilai LDR rendah (terang) = Perangkap MATI");
  Serial.printf("- Ambang batas fixed: %d (±%d histeresis)\n", THRESHOLD, HYSTERESIS);
  
  // Atur rute web server
  server.on("/", HTTP_GET, handleRoot);
  server.on("/manifest.json", HTTP_GET, handleManifest);
  server.on("/sw.js", HTTP_GET, handleServiceWorker);
  server.on("/api/state", HTTP_GET, handleApiState);
  server.on("/api/control", HTTP_POST, handleApiControl);
  server.onNotFound([]() {
    server.send(404, "text/plain", "Tidak ditemukan");
  });
  
  server.begin();
  Serial.println("PWA web server dengan smart footer telah dimulai!\n");
}

void loop() {
  server.handleClient();
  
  // Sampling LDR dan perbarui logika kontrol
  uint32_t now = millis();
  if (now - lastSampleMs >= SAMPLE_INTERVAL_MS) {
    lastSampleMs = now;
    
    ldrRaw = analogRead(PIN_LDR);
    
    // Exponential moving average untuk penghalusan
    if (ldrAvg < 0) {
      ldrAvg = ldrRaw;
    } else {
      ldrAvg = 0.85f * ldrAvg + 0.15f * ldrRaw;
    }
    
    // DIKOREKSI: Perbarui status kegelapan dengan histeresis
    bool newDark = isDark;
    if (ldrAvg >= (THRESHOLD + HYSTERESIS)) {  // DIPERBAIKI: >= untuk kondisi gelap
      newDark = true;   // Gelap saat pembacaan LDR TINGGI
    } else if (ldrAvg <= (THRESHOLD - HYSTERESIS)) {  // DIPERBAIKI: <= untuk kondisi terang
      newDark = false;  // Terang saat pembacaan LDR RENDAH
    }
    
    if (newDark != isDark) {
      isDark = newDark;
      Serial.printf("Perubahan cahaya: %s (ldr=%.1f, ambang=%d±%d)\n", 
                    isDark ? "GELAP" : "TERANG", ldrAvg, THRESHOLD, HYSTERESIS);
    }
    
    applyControlLogic();
  }
}