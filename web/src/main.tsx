// StrictMode double-invokes effects in development. The socket effect
// cleans up the first connection, so only one owner session remains.
import React from 'react';
import { createRoot } from 'react-dom/client';
import App from './App';
import './style.css';

createRoot(document.getElementById('root')!).render(<React.StrictMode><App /></React.StrictMode>);
