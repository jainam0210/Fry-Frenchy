import React from 'react';
import './DataDisplay.css';

const DataDisplay = ({ actualRPM, setpointRPM, connectionStatus, systemMode, pwmValue, autotuneStatus }) => {
  const getSystemModeDisplay = () => {
    switch (systemMode) {
      case 'IDLE':
        return { icon: '⏸️', text: 'IDLE', color: 'gray' };
      case 'RUNNING':
        return { icon: '▶️', text: 'RUNNING', color: 'green' };
      case 'AUTOTUNING':
        return { icon: '🔧', text: 'AUTOTUNING', color: 'orange' };
      default:
        return { icon: '❓', text: 'UNKNOWN', color: 'red' };
    }
  };

  const modeDisplay = getSystemModeDisplay();

  return (
    <div className="data-display">
      <div className="status-indicators">
        <div className="status-indicator">
          <span className={`status ${connectionStatus}`}>
            {connectionStatus === 'connected' ? '🟢 Connected' : '🔴 Disconnected'}
          </span>
        </div>
        
        <div className="mode-indicator">
          <span className={`mode ${modeDisplay.color}`}>
            {modeDisplay.icon} {modeDisplay.text}
          </span>
        </div>
      </div>
      
      <div className="data-values">
        <div className="data-item actual-rpm">
          <h2>Actual RPM</h2>
          <div className="value">{Math.round(actualRPM) || 0}</div>
        </div>
        
        <div className="data-item setpoint-rpm">
          <h2>
            {systemMode === 'AUTOTUNING' ? 'Autotune Setpoint' : 'Target RPM'}
          </h2>
          <div className="value">{Math.round(setpointRPM) || 0}</div>
        </div>
        
        <div className="data-item error">
          <h2>Error</h2>
          <div className="value">{Math.round((setpointRPM - actualRPM)) || 0}</div>
        </div>

        {systemMode === 'RUNNING' && (
          <div className="data-item pwm-value">
            <h2>PWM Value</h2>
            <div className="value">{pwmValue || 0}</div>
          </div>
        )}

        {systemMode === 'AUTOTUNING' && autotuneStatus && (
          <div className="data-item autotune-status">
            <h2>Autotune Status</h2>
            <div className="status-text">{autotuneStatus}</div>
          </div>
        )}
      </div>
    </div>
  );
};

export default DataDisplay;