import React, { useState } from 'react';
import './Controls.css';

const Controls = ({ 
  onSetpointChange, 
  onSingleAutotune,
  onMultiAutotune,
  onStopMotor,
  isMotorRunning, 
  currentSetpoint, 
  currentPID,
  systemMode,
  autotuneResults
}) => {
  const [localSetpoint, setLocalSetpoint] = useState(currentSetpoint || 0);
  const [inputValue, setInputValue] = useState(currentSetpoint || 0);
  const [localKp, setLocalKp] = useState(currentPID?.kp || 1.0);
  const [localKi, setLocalKi] = useState(currentPID?.ki || 0.1);
  const [localKd, setLocalKd] = useState(currentPID?.kd || 0.01);

  const handleInputChange = (value) => {
    setInputValue(value);
  };

  const handleSetpointSubmit = () => {
    const numValue = parseInt(inputValue);
    if (!isNaN(numValue) && numValue >= -300 && numValue <= 300) {
      setLocalSetpoint(numValue);
      onSetpointChange(numValue);
    }
  };

  const handleSliderChange = (value) => {
    const numValue = parseInt(value);
    setInputValue(numValue);
    setLocalSetpoint(numValue);
    onSetpointChange(numValue);
  };

  const handleKeyPress = (e) => {
    if (e.key === 'Enter') {
      handleSetpointSubmit();
    }
  };

  // Update local PID values when currentPID changes (from autotune)
  React.useEffect(() => {
    // Look for final autotune results first
    const finalResult = autotuneResults.find(result => result.event === 'autotune_summary');
    
    if (finalResult) {
      // Use final averaged values if available
      setLocalKp(finalResult.avgKp || 0);
      setLocalKi(finalResult.avgKi || 0);
      setLocalKd(finalResult.avgKd || 0);
    } else if (currentPID) {
      // Fall back to currentPID if no final results
      setLocalKp(currentPID.kp || 0);
      setLocalKi(currentPID.ki || 0);
      setLocalKd(currentPID.kd || 0);
    }
  }, [currentPID, autotuneResults]);

  // Update local setpoint and input value when currentSetpoint changes externally
  React.useEffect(() => {
    if (currentSetpoint !== undefined && currentSetpoint !== localSetpoint) {
      setLocalSetpoint(currentSetpoint);
      setInputValue(currentSetpoint);
    }
    // eslint-disable-next-line
  }, [currentSetpoint]);

  return (
    <div className="controls-grid">
      {/* Top Row - 3 columns */}
      <div className="top-row">
        <div className="control-column">
          <h3>Motor Control</h3>
          <div className="motor-control-content">
            <div className="motor-status-indicator">
              <span className="status-label">System Status</span>
              <span className={`status-value motor-${systemMode.toLowerCase()}`}>
                {systemMode === 'IDLE' ? '🔴 IDLE' : 
                 systemMode === 'RUNNING' ? '🟢 RUNNING' : 
                 systemMode === 'AUTOTUNING' ? '🟡 TUNING' : '⚪ ' + systemMode}
              </span>
            </div>
            <button 
              className="stop-btn-enhanced"
              onClick={onStopMotor}
              disabled={systemMode === 'IDLE'}
            >
              {systemMode === 'IDLE' ? '🔴 STOPPED' : '⏹ STOP MOTOR'}
            </button>
            <div className="motor-info">
              <span className="motor-info-text">
                {systemMode === 'IDLE' ? 'Motor is stopped' : 
                 systemMode === 'RUNNING' ? 'Motor is active' : 
                 systemMode === 'AUTOTUNING' ? 'Calibrating parameters...' : 'Unknown state'}
              </span>
            </div>
          </div>
        </div>

        <div className="control-column">
          <h3>Setpoint Control</h3>
          <div className="setpoint-content">
            <div className="setpoint-status-indicator">
              <span className="status-label">Target Speed</span>
              <span className={`status-value ${systemMode === 'AUTOTUNING' ? 'autotuning' : ''}`}>
                {localSetpoint} RPM
              </span>
            </div>
            <div className="setpoint-input-section">
              <input
                type="number"
                min="-300"
                max="300"
                value={inputValue}
                onChange={(e) => handleInputChange(e.target.value)}
                onKeyPress={handleKeyPress}
                className={`setpoint-input ${parseInt(inputValue) !== localSetpoint ? 'has-changes' : ''}`}
                disabled={systemMode === 'AUTOTUNING'}
                placeholder="RPM"
              />
              <button
                onClick={handleSetpointSubmit}
                className={`set-btn ${parseInt(inputValue) !== localSetpoint ? 'has-changes' : ''}`}
                disabled={systemMode === 'AUTOTUNING'}
              >
                📡 {parseInt(inputValue) !== localSetpoint ? 'Apply' : 'Set'}
              </button>
            </div>
            <input
              type="range"
              min="-300"
              max="300"
              value={localSetpoint}
              onChange={(e) => handleSliderChange(e.target.value)}
              className="setpoint-slider-compact"
              disabled={systemMode === 'AUTOTUNING'}
            />
            <div className="range-labels-compact">
              <span>-300</span>
              <span>{localSetpoint}</span>
              <span>300</span>
            </div>
          </div>
        </div>

        <div className="control-column">
          <h3>Autotune</h3>
          <div className="autotune-content">
            <div className="autotune-status-indicator">
              <span className="status-label">PID Calibration</span>
              <span className={`status-value autotune-${systemMode === 'AUTOTUNING' ? 'active' : 'ready'}`}>
                {systemMode === 'AUTOTUNING' ? '🔧 IN PROGRESS' : '⚙️ READY'}
              </span>
            </div>
            <button 
              className="autotune-btn-enhanced"
              onClick={onMultiAutotune}
              disabled={systemMode === 'AUTOTUNING'}
            >
              {systemMode === 'AUTOTUNING' ? '🔧 TUNING...' : '� START AUTOTUNE'}
            </button>
            <div className="autotune-info-enhanced">
              <span className="autotune-info-text">
                {systemMode === 'AUTOTUNING' 
                  ? 'Optimizing control parameters...' 
                  : 'Automatically optimize PID values'}
              </span>
            </div>
          </div>
        </div>
      </div>

      {/* Bottom Row - 2 columns */}
      <div className="bottom-row">
        <div className="control-column pid-column">
          <h3>PID Parameters</h3>
          <div className="pid-content">
            <div className="pid-values-grid">
              <div className="pid-item">
                <span className="pid-label">Kp</span>
                <span className="pid-value-compact">{localKp.toFixed(4)}</span>
              </div>
              <div className="pid-item">
                <span className="pid-label">Ki</span>
                <span className="pid-value-compact">{localKi.toFixed(4)}</span>
              </div>
              <div className="pid-item">
                <span className="pid-label">Kd</span>
                <span className="pid-value-compact">{localKd.toFixed(4)}</span>
              </div>
            </div>
            <div className="pid-status">
              {(localKp === 0 && localKi === 0 && localKd === 0) 
                ? 'Not tuned - Run autotune first' 
                : autotuneResults.find(result => result.event === 'autotune_summary')
                  ? 'Final averaged parameters' 
                  : 'Parameters from last autotune'}
            </div>
          </div>
        </div>

        {autotuneResults.length > 0 ? (
          <div className="control-column results-column">
            <h3>Latest Results</h3>
            <div className="results-content">
              <div className="results-grid">
                {autotuneResults.slice(0, 6).map((result, index) => (
                  <div key={index} className="result-item-grid">
                    <div className="result-header">
                      {result.event === 'autotune_summary' ? 'Final' : `R${result.round || index + 1}`}
                    </div>
                    <div className="result-values-compact">
                      <div className="result-param-compact">
                        <span className="param-label">Kp</span>
                        <span className="param-value">{(result.avgKp || result.Kp || 0).toFixed(3)}</span>
                      </div>
                      <div className="result-param-compact">
                        <span className="param-label">Ki</span>
                        <span className="param-value">{(result.avgKi || result.Ki || 0).toFixed(3)}</span>
                      </div>
                      <div className="result-param-compact">
                        <span className="param-label">Kd</span>
                        <span className="param-value">{(result.avgKd || result.Kd || 0).toFixed(3)}</span>
                      </div>
                    </div>
                  </div>
                ))}
              </div>
            </div>
          </div>
        ) : (
          <div className="control-column results-column">
            <h3>Latest Results</h3>
            <div className="results-placeholder">
              <div className="placeholder-text">
                🔧 No autotune results yet
              </div>
              <div className="placeholder-subtext">
                Run autotune to see results here
              </div>
            </div>
          </div>
        )}
      </div>
    </div>
  );
};

export default Controls;