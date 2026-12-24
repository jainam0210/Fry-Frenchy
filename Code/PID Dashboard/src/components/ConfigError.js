import React from 'react';
import './ConfigError.css';

const ConfigError = ({ missing }) => (
  <div className="config-error" role="alert">
    <h1>MQTT configuration missing</h1>
    <p>The dashboard cannot connect because these variables are not set:</p>
    <ul>
      {missing.map((name) => (
        <li key={name}><code>{name}</code></li>
      ))}
    </ul>
    <p>
      Copy <code>.env.example</code> to <code>.env</code> in this dashboard's folder, fill in
      the values, then restart <code>npm start</code> (or rebuild).
    </p>
  </div>
);

export default ConfigError;
