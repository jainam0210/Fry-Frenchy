import React from 'react';
import {
  Chart as ChartJS,
  CategoryScale,
  LinearScale,
  PointElement,
  LineElement,
  Title,
  Tooltip,
  Legend,
} from 'chart.js';
import { Line } from 'react-chartjs-2';
import './MotorChart.css';

ChartJS.register(
  CategoryScale,
  LinearScale,
  PointElement,
  LineElement,
  Title,
  Tooltip,
  Legend
);

const MotorChart = ({ chartData }) => {
  // Calculate dynamic y-axis range based on recent data
  const allValues = [...(chartData.actualRPM || []), ...(chartData.setpointRPM || [])];
  const validValues = allValues.filter(v => v !== null && v !== undefined && !isNaN(v));
  
  let yMin = -50;
  let yMax = 200;
  
  if (validValues.length > 0) {
    const minVal = Math.min(...validValues);
    const maxVal = Math.max(...validValues);
    const range = maxVal - minVal;
    const padding = Math.max(30, range * 0.2); // 20% padding or minimum 30 RPM
    
    yMin = Math.floor(minVal - padding);
    yMax = Math.ceil(maxVal + padding);
    
    // Ensure minimum range visibility
    if (yMax - yMin < 60) {
      const center = (yMax + yMin) / 2;
      yMin = Math.floor(center - 30);
      yMax = Math.ceil(center + 30);
    }
  }

  const options = {
    responsive: true,
    maintainAspectRatio: false,
    plugins: {
      legend: {
        position: 'top',
      },
      title: {
        display: true,
        text: 'Real-time Motor RPM',
      },
    },
    scales: {
      y: {
        min: yMin,
        max: yMax,
        title: {
          display: true,
          text: 'RPM'
        }
      },
      x: {
        title: {
          display: true,
          text: 'Time'
        }
      }
    },
    animation: {
      duration: 0
    },
  };

  const data = {
    labels: chartData.labels || [],
    datasets: [
      {
        label: 'Actual RPM',
        data: chartData.actualRPM || [],
        borderColor: 'rgb(75, 192, 192)',
        backgroundColor: 'rgba(75, 192, 192, 0.2)',
        tension: 0.8,
        pointRadius: 0, // Hide points for cleaner look
      },
      {
        label: 'Setpoint RPM',
        data: chartData.setpointRPM || [],
        borderColor: 'rgb(255, 99, 132)',
        backgroundColor: 'rgba(255, 99, 132, 0.2)',
        tension: 0.8,
        pointRadius: 0, // Hide points for cleaner look
      },
    ],
  };

  return (
    <div className="motor-chart">
      <Line options={options} data={data} />
    </div>
  );
};

export default MotorChart;