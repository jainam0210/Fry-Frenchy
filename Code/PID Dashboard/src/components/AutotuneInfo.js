import React from 'react';
import './AutotuneInfo.css';

const AutotuneInfo = ({ onClose }) => {
  return (
    <div className="autotune-info-overlay">
      <div className="autotune-info-modal">
        <div className="autotune-info-header">
          <h2>🔧 PID Autotuning Method</h2>
          <button className="close-btn" onClick={onClose}>✕</button>
        </div>
        
        <div className="autotune-info-content">
          <div className="section">
            <h3>📊 What is PID Autotuning?</h3>
            <p>
              PID Autotuning is an automated process that determines the optimal Proportional (P), 
              Integral (I), and Derivative (D) parameters for your motor control system. Instead of 
              manually adjusting these values through trial and error, the system automatically 
              finds the best settings for stable and responsive control.
            </p>
          </div>

          <div className="section">
            <h3>⚙️ How It Works</h3>
            <div className="steps">
              <div className="step">
                <div className="step-number">1</div>
                <div className="step-content">
                  <h4>System Excitation</h4>
                  <p>The system applies a step input to the motor and observes the response</p>
                </div>
              </div>
              
              <div className="step">
                <div className="step-number">2</div>
                <div className="step-content">
                  <h4>Response Analysis</h4>
                  <p>Analyzes oscillation patterns, overshoot, and settling time</p>
                </div>
              </div>
              
              <div className="step">
                <div className="step-number">3</div>
                <div className="step-content">
                  <h4>Parameter Calculation</h4>
                  <p>Uses Tyreus-Luyben tuning rules to calculate optimal PID values from relay feedback</p>
                </div>
              </div>
              
              <div className="step">
                <div className="step-number">4</div>
                <div className="step-content">
                  <h4>Validation</h4>
                  <p>Tests the new parameters and refines if necessary</p>
                </div>
              </div>
            </div>
          </div>

          <div className="section">
            <h3>📈 Benefits</h3>
            <div className="benefits-grid">
              <div className="benefit-card">
                <div className="benefit-icon">🎯</div>
                <h4>Optimal Performance</h4>
                <p>Automatically finds the best balance between stability and responsiveness</p>
              </div>
              
              <div className="benefit-card">
                <div className="benefit-icon">⏱️</div>
                <h4>Time Saving</h4>
                <p>Eliminates hours of manual tuning and guesswork</p>
              </div>
              
              <div className="benefit-card">
                <div className="benefit-icon">🔄</div>
                <h4>Consistent Results</h4>
                <p>Provides repeatable, scientifically-based parameter selection</p>
              </div>
              
              <div className="benefit-card">
                <div className="benefit-icon">📊</div>
                <h4>Data-Driven</h4>
                <p>Based on actual system response rather than theoretical estimates</p>
              </div>
            </div>
          </div>

          <div className="section">
            <h3>🚀 Using Autotune</h3>
            <div className="usage-steps">
              <p><strong>1. Prepare:</strong> Ensure your motor is properly connected and the system is stable</p>
              <p><strong>2. Start:</strong> Click the "🚀 START AUTOTUNE" button in the dashboard</p>
              <p><strong>3. Wait:</strong> The process typically takes 30-60 seconds to complete</p>
              <p><strong>4. Review:</strong> Check the results in the "Latest Results" section</p>
              <p><strong>5. Apply:</strong> The system automatically applies the optimized parameters</p>
            </div>
          </div>

          <div className="section warning">
            <h3>⚠️ Important Notes</h3>
            <ul>
              <li>Ensure the motor system is stable and properly connected before starting</li>
              <li>The motor will oscillate during tuning - this is normal behavior</li>
              <li>Do not interrupt the process once started</li>
              <li>Multiple rounds may be performed for better accuracy</li>
              <li>Results are automatically saved and applied to your system</li>
            </ul>
          </div>
        </div>

        <div className="autotune-info-footer">
          <button className="close-footer-btn" onClick={onClose}>
            Got it! Close
          </button>
        </div>
      </div>
    </div>
  );
};

export default AutotuneInfo;