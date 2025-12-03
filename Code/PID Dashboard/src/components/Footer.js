import React from 'react';
import './Footer.css';

const Footer = () => {
  return (
    <footer className="footer">
      <div className="footer-content">
        <div className="footer-left">
          <div className="footer-logo">
            <svg viewBox="0 0 24 24" fill="none" xmlns="http://www.w3.org/2000/svg">
              <circle cx="12" cy="12" r="3" stroke="currentColor" strokeWidth="2"/>
              <path d="M12 1v6m0 8v6m11-7h-6m-8 0H1" stroke="currentColor" strokeWidth="2"/>
            </svg>
            <span>Motor Dashboard</span>
          </div>
          <p className="footer-description">
            Real-time PID motor control system for ESP32 with MQTT integration.
          </p>
        </div>
        
        <div className="footer-center">
          <div className="footer-section">
            <h4>System Info</h4>
            <ul>
              <li>ESP32 Based</li>
              <li>MQTT Protocol</li>
              <li>PID Controller</li>
              <li>Real-time Data</li>
            </ul>
          </div>
        </div>
        
        <div className="footer-right">
          <div className="footer-section">
            <h4>Status</h4>
            <div className="status-indicators">
              <div className="status-item">
                <span className="status-dot"></span>
                <span>System Online</span>
              </div>
              <div className="version-info">
                v1.0.0 | {new Date().getFullYear()}
              </div>
            </div>
          </div>
        </div>
      </div>
      
      <div className="footer-bottom">
        <p>&copy; {new Date().getFullYear()} Motor Dashboard. Built for ESP32 Motor Control Systems.</p>
      </div>
    </footer>
  );
};

export default Footer;