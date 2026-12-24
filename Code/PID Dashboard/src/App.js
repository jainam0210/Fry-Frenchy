import React, { useState, useEffect, useRef } from 'react';
import mqtt from 'mqtt';
import './App.css';
import Header from './components/Header';
import DataDisplay from './components/DataDisplay';
import MotorChart from './components/MotorChart';
import Controls from './components/Controls';
import Footer from './components/Footer';
import AutotuneInfo from './components/AutotuneInfo';
import ConfigError from './components/ConfigError';

// CRA inlines these into the browser bundle at build time, so they are not secret.
const mqttEnv = {
  REACT_APP_MQTT_URL: process.env.REACT_APP_MQTT_URL,
  REACT_APP_MQTT_USERNAME: process.env.REACT_APP_MQTT_USERNAME,
  REACT_APP_MQTT_PASSWORD: process.env.REACT_APP_MQTT_PASSWORD
};
const missingMqttEnv = Object.keys(mqttEnv).filter((name) => !mqttEnv[name]?.trim());

function Dashboard() {
  // State management
  const [connectionStatus, setConnectionStatus] = useState('disconnected');
  const [actualRPM, setActualRPM] = useState(0);
  const [setpointRPM, setSetpointRPM] = useState(0);
  const [systemMode, setSystemMode] = useState('IDLE'); // IDLE, RUNNING, AUTOTUNING
  const [pwmValue, setPwmValue] = useState(0);
  const [autotuneStatus, setAutotuneStatus] = useState('');
  const [pidParams, setPidParams] = useState({ kp: 0.0, ki: 0.0, kd: 0.0 });
  const [autotuneResults, setAutotuneResults] = useState([]);
  const [showAutotuneInfo, setShowAutotuneInfo] = useState(false);
  const [chartData, setChartData] = useState({
    labels: [],
    actualRPM: [],
    setpointRPM: []
  });

  const mqttClient = useRef(null);
  const dataPointsLimit = 75; // Keep last 75 data points (15 seconds at 200ms interval)

  // MQTT configuration, read from .env (see .env.example)
  const mqttConfig = {
    host: mqttEnv.REACT_APP_MQTT_URL,
    options: {
      username: mqttEnv.REACT_APP_MQTT_USERNAME,
      password: mqttEnv.REACT_APP_MQTT_PASSWORD,
      clientId: `motor-dashboard-${Math.random().toString(16).substr(2, 8)}`,
      clean: true,
      reconnectPeriod: 2000,
      connectTimeout: 10000,
      keepalive: 60
    }
  };

  // Topics as per ESP32 firmware
  const topics = {
    status: 'motor/status',
    setpoint: 'motor/command/setpoint',
    autotuneResult: 'motor/autotune/result',
  };

  // Initialize MQTT connection
  useEffect(() => {
    const connectMQTT = () => {
      try {
        mqttClient.current = mqtt.connect(mqttConfig.host, mqttConfig.options);

        mqttClient.current.on('connect', () => {
          console.log('Connected to MQTT broker');
          setConnectionStatus('connected');
          
          // Subscribe to ESP32 status topic
          mqttClient.current.subscribe(topics.status, (err) => {
            if (err) {
              console.error('Failed to subscribe to status topic:', err);
            } else {
              console.log('Subscribed to status topic:', topics.status);
            }
          });

          // Subscribe to ESP32 autotune result topic
          mqttClient.current.subscribe(topics.autotuneResult, (err) => {
            if (err) {
              console.error('Failed to subscribe to autotune result topic:', err);
            } else {
              console.log('Subscribed to autotune result topic:', topics.autotuneResult);
            }
          });
        });

        mqttClient.current.on('message', (topic, message) => {
          if (topic === topics.status) {
            try {
              const data = JSON.parse(message.toString());
              console.log('Status message:', data);
              
              // Handle state-aware messages based on mode
              setSystemMode(data.mode || 'IDLE');
              setActualRPM(data.actualRPM || 0);
              
              if (data.mode === 'IDLE') {
                // IDLE: {"mode":"IDLE", "actualRPM":...}
                setSetpointRPM(0);
                setPwmValue(0);
                setAutotuneStatus('');
              } else if (data.mode === 'RUNNING') {
                // RUNNING: {"mode":"RUNNING", "targetRPM":..., "actualRPM":..., "pwm":...}
                setSetpointRPM(data.targetRPM || 0);
                setPwmValue(data.pwm || 0);
                setAutotuneStatus('');
              } else if (data.mode === 'AUTOTUNING') {
                // AUTOTUNING: {"mode":"AUTOTUNING", "setpoint":..., "actualRPM":..., "status":"..."}
                setSetpointRPM(data.setpoint || 0);
                setAutotuneStatus(data.status || 'Autotuning...');
                setPwmValue(0); // PWM not provided during autotuning
              }

              // Update chart data
              const timestamp = new Date().toLocaleTimeString();
              setChartData(prev => {
                const newLabels = [...prev.labels, timestamp];
                const newActualRPM = [...prev.actualRPM, data.actualRPM || 0];
                const newSetpointRPM = [...prev.setpointRPM, 
                  data.targetRPM || data.setpoint || 0];
                
                if (newLabels.length > dataPointsLimit) {
                  newLabels.shift();
                  newActualRPM.shift();
                  newSetpointRPM.shift();
                }
                return {
                  labels: newLabels,
                  actualRPM: newActualRPM,
                  setpointRPM: newSetpointRPM
                };
              });
            } catch (error) {
              console.error('Error parsing status message:', error);
            }
          } else if (topic === topics.autotuneResult) {
            try {
              const data = JSON.parse(message.toString());
              console.log('Autotune result:', data);

              // Only keep round_complete and final summary in Latest Results
              if (data.event === 'autotune_round_complete' || data.event === 'autotune_summary') {
                setAutotuneResults(prev => {
                  // Optional lightweight de-duplication by round/event
                  const filtered = prev.filter(r => {
                    if (data.event === 'autotune_summary') {
                      return r.event !== 'autotune_summary';
                    }
                    return !(r.event === 'autotune_round_complete' && r.round === data.round);
                  });
                  return [data, ...filtered].slice(0, 10);
                });

                // Update PID parameters for UI display
                setPidParams({
                  kp: data.avgKp || data.Kp || 0,
                  ki: data.avgKi || data.Ki || 0,
                  kd: data.avgKd || data.Kd || 0
                });
              }
              // Ignore other events (stabilizing/oscillating) for the results grid
            } catch (error) {
              console.error('Error parsing autotune result:', error);
            }
          }
        });

        mqttClient.current.on('error', (error) => {
          console.error('MQTT connection error:', error);
          console.error('Error name:', error.name);
          console.error('Error message:', error.message);
          if (error.code) console.error('Error code:', error.code);
          setConnectionStatus('disconnected');
        });

        mqttClient.current.on('offline', () => {
          console.log('MQTT client offline');
          setConnectionStatus('disconnected');
        });

        mqttClient.current.on('reconnect', () => {
          console.log('MQTT client reconnecting...');
          setConnectionStatus('reconnecting');
        });
        
        mqttClient.current.on('close', () => {
          console.log('MQTT connection closed');
          setConnectionStatus('disconnected');
        });

      } catch (error) {
        console.error('Failed to connect to MQTT broker:', error);
        setConnectionStatus('disconnected');
      }
    };

    connectMQTT();

    // Cleanup on unmount
    return () => {
      if (mqttClient.current) {
        mqttClient.current.end();
      }
    };
  }, []); // eslint-disable-line react-hooks/exhaustive-deps

  // Control functions
  // Send setpoint as a plain number string (as expected by ESP32)
  const handleSetpointChange = (newSetpoint) => {
    if (mqttClient.current && connectionStatus === 'connected') {
      mqttClient.current.publish(topics.setpoint, String(newSetpoint), (err) => {
        if (err) {
          console.error('Failed to publish setpoint:', err);
        } else {
          console.log('Published setpoint:', newSetpoint);
        }
      });
    }
  };

  // Start autotune
  const handleMultiAutotune = () => {
    if (mqttClient.current && connectionStatus === 'connected') {
      mqttClient.current.publish(topics.setpoint, '9999', (err) => {
        if (err) {
          console.error('Failed to start multi autotune:', err);
        } else {
          console.log('Started autotune');
          setAutotuneResults([]); // Clear previous results
        }
      });
    }
  };

  // Stop motor (setpoint = 0)
  const handleStopMotor = () => {
    handleSetpointChange(0);
  };

  // Check if motor is running
  const isMotorRunning = systemMode === 'RUNNING' || systemMode === 'AUTOTUNING';

  return (
    <div className="App">
      <Header onAutotuneInfoClick={() => setShowAutotuneInfo(true)} />
      
      <main className="main-content">
        <div className="north-panel">
          <DataDisplay 
            actualRPM={actualRPM}
            setpointRPM={setpointRPM}
            connectionStatus={connectionStatus}
            systemMode={systemMode}
            pwmValue={pwmValue}
            autotuneStatus={autotuneStatus}
          />
          
          <MotorChart chartData={chartData} />
        </div>
        
        <div className="south-panel">
          <Controls 
            onSetpointChange={handleSetpointChange}
            onMultiAutotune={handleMultiAutotune}
            onStopMotor={handleStopMotor}
            isMotorRunning={isMotorRunning}
            currentSetpoint={setpointRPM}
            currentPID={pidParams}
            systemMode={systemMode}
            autotuneResults={autotuneResults}
          />
        </div>
      </main>
      
      <Footer />
      
      {showAutotuneInfo && (
        <AutotuneInfo onClose={() => setShowAutotuneInfo(false)} />
      )}
    </div>
  );
}

function App() {
  if (missingMqttEnv.length > 0) {
    return <ConfigError missing={missingMqttEnv} />;
  }
  return <Dashboard />;
}

export default App;
