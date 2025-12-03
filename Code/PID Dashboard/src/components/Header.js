import React from 'react';
import './Header.css';

const Header = ({ onAutotuneInfoClick }) => {
  return (
    <header className="header">
      <div className="header-content">
        <div className="logo-section">
          <div className="logo-icon">
            <svg viewBox="0 0 24 24" fill="none" xmlns="http://www.w3.org/2000/svg">
              <circle cx="12" cy="12" r="3" stroke="currentColor" strokeWidth="2"/>
              <path d="M12 1v6m0 8v6m11-7h-6m-8 0H1" stroke="currentColor" strokeWidth="2"/>
            </svg>
          </div>
          <h1>Motor Dashboard</h1>
        </div>
        
        <div className="header-actions">
          <div className="status-badges">
            <div className="badge">⚡ ESP32</div>
            <div className="badge">📡 MQTT</div>
          </div>
          
          <button 
            className="info-btn" 
            onClick={onAutotuneInfoClick}
            title="Learn about PID Autotuning"
          >
            <span className="info-icon">💡</span>
            <span className="info-text">Autotune Info</span>
          </button>
        </div>
      </div>
    </header>
  );
};

export default Header;