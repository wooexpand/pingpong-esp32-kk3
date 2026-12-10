// Dev server proxies the board AP, so `npm run dev` can talk to a live ESP32.
// Bump the service-worker cache id when the page or the protocol changes,
// or a phone can keep serving an older KK2/KK3 shell.
// /api is NetworkOnly: a cached status would lie about whether the wheels are spinning.
import { defineConfig } from 'vite';
import react from '@vitejs/plugin-react';
import { VitePWA } from 'vite-plugin-pwa';

export default defineConfig({
  plugins: [react(), VitePWA({
    registerType: 'autoUpdate',
    includeAssets: ['icons/icon-192.png', 'icons/icon-512.png', 'apple-touch-icon.png'],
    manifest: {
      name: 'KK3 Motors', short_name: 'KK3',
      description: 'Upper and lower motor PWM control for the KK3 launcher',
      start_url: '/', scope: '/', display: 'standalone',
      background_color: '#0e1829', theme_color: '#0e1829',
      icons: [
        { src: '/icons/icon-192.png', sizes: '192x192', type: 'image/png' },
        { src: '/icons/icon-512.png', sizes: '512x512', type: 'image/png', purpose: 'any maskable' }
      ]
    },
    workbox: { cacheId: 'kk3-motor-v1', navigateFallback: '/index.html', runtimeCaching: [{
      urlPattern: /\/api\//,
      handler: 'NetworkOnly'
    }] }
  })],
  server: {
    port: 5173,
    proxy: {
      '/api': { target: 'http://192.168.4.1', changeOrigin: true },
      '/ws': { target: 'ws://192.168.4.1:81', ws: true, changeOrigin: true },
    },
  },
  build: { assetsInlineLimit: 0, outDir: 'dist' }
});
