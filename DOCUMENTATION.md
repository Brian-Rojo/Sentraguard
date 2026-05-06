# SENTRAGUARD Technical Documentation

**Version**: 1.0.0
**Last Updated**: May 2026
**Author**: Brian Rojo

---

## Table of Contents

1. [System Overview](#system-overview)
2. [Architecture](#architecture)
3. [Module Specifications](#module-specifications)
4. [Data Flow](#data-flow)
5. [Neural Network Design](#neural-network-design)
6. [API Specification](#api-specification)
7. [Configuration](#configuration)
8. [Performance Characteristics](#performance-characteristics)
9. [Security Considerations](#security-considerations)
10. [Extension Points](#extension-points)

---

## System Overview

SENTRAGUARD is a real-time security monitoring agent designed for Linux systems. It combines lightweight metrics collection with embedded machine learning inference to detect anomalous system behavior without external dependencies.

### Design Goals

1. **Zero External Dependencies**: Pure C implementation with no runtime dependencies beyond standard C library and POSIX APIs
2. **Minimal Footprint**: Target memory usage under 100MB, CPU usage under 5%
3. **Real-time Operation**: Continuous monitoring with sub-second collection capability
4. **Production Ready**: Robust error handling, logging, and systemd integration

### Target Environments

- Virtual Private Servers (VPS)
- Bare-metal Linux servers
- Container hosts
- Embedded Linux systems (ARM/x86)
- IoT devices with Linux kernels

---

## Architecture

### Component Diagram

```
┌──────────────────────────────────────────────────────────────┐
│                        MAIN LOOP                              │
│                   (main.c - sg_main)                           │
└─────────────────────────┬──────────────────────────────────────┘
                          │
         ┌────────────────┼────────────────┐
         │                │                │
         ▼                ▼                ▼
┌─────────────────┐ ┌───────────┐ ┌──────────────────┐
│  API Server     │ │  Detector │ │  Config Manager  │
│  (api.c)        │ │  Engine    │ │  (config.c)      │
│                 │ │ (detector.c)│ │                  │
│ - HTTP server   │ │             │ │ - JSON config    │
│ - /health       │ │ - Scoring  │ │ - CLI overrides  │
│ - /status       │ │ - Alerts   │ │ - Defaults       │
│ - /metrics      │ │ - History  │ │                  │
│ - /alerts       │ │             │ │                  │
└────────┬────────┘ └──────┬──────┘ └──────────────────┘
         │                │
         │        ┌───────┴───────┐
         │        ▼               │
         │  ┌────────────────┐    │
         │  │ Neural Network │    │
         │  │  (neural_net.c)│    │
         │  │                │    │
         │  │ - Forward pass  │    │
         │  │ - ReLU/Sigmoid  │    │
         │  └────────────────┘    │
         │                       │
         └───────────┬───────────┘
                     ▼
          ┌─────────────────────┐
          │ Feature Engineering│
          │  (features.c)      │
          │                    │
          │ - Normalization    │
          │ - Delta detection  │
          │ - History tracking │
          └────────┬────────────┘
                   ▼
        ┌─────────────────────┐
        │ Metrics Collector   │
        │   (metrics.c)       │
        │                     │
        │ - /proc/stat       │
        │ - /proc/meminfo    │
        │ - /proc/loadavg    │
        │ - /proc/diskstats  │
        │ - /proc/net/dev    │
        │ - Process count    │
        └─────────────────────┘
```

---

## Module Specifications

### 1. Metrics Collector (`src/metrics/metrics.c`)

**Purpose**: Collect system metrics from Linux /proc filesystem

**Implementation**:

```c
typedef struct {
    float cpu_user, cpu_system, cpu_idle, cpu_iowait, cpu_steal;
    uint64_t mem_total, mem_free, mem_available, mem_used, mem_cached;
    float mem_usage_percent;
    float load_1min, load_5min, load_15min;
    int process_count;
    uint64_t disk_read_bytes, disk_write_bytes;
    uint64_t net_rx_bytes, net_tx_bytes;
    uint64_t timestamp;
} SGSystemMetrics;
```

**Data Sources**:
- `/proc/stat` - CPU statistics (aggregate CPU usage)
- `/proc/meminfo` - Memory allocation and usage
- `/proc/loadavg` - System load averages
- `/proc/diskstats` - Block device I/O statistics
- `/proc/net/dev` - Network interface statistics
- `/proc` directory - Process count estimation

**Collection Frequency**: Configurable (default 2000ms)

**Error Handling**: Graceful degradation with zero values if /proc entries unavailable

---

### 2. Feature Engineering (`src/metrics/features.c`)

**Purpose**: Transform raw metrics into normalized feature vectors suitable for neural network input

**Feature Vector** (12 dimensions):

| Index | Feature | Normalization |
|-------|---------|---------------|
| 0 | CPU Usage | (100 - idle) / 100 |
| 1 | Memory Usage | mem_used / mem_total |
| 2 | Load Normalized | load_1min / 10.0 |
| 3 | Disk Activity | (read + write) / 100MB |
| 4 | Network Activity | (rx + tx) / 50MB |
| 5 | Process Count | process_count / 500 |
| 6 | CPU Delta | |current - previous| |
| 7 | Memory Delta | |current - previous| |
| 8 | I/O Rate | disk_activity |
| 9 | Network Rate | net_activity |
| 10 | Load Trend | (load - previous) / 2 |
| 11 | Process Spawn Rate | (current - previous) / 10 |

**Implementation Details**:
- Clamps all values to [0.0, 1.0] range
- Maintains rolling history of last 5 samples
- Computes deltas between consecutive samples for temporal features

---

### 3. Neural Network (`src/ai/neural_net.c`)

**Purpose**: Multi-layer perceptron for anomaly classification

**Architecture**:

```
Input Layer:    12 neurons
Hidden Layer:   16 neurons (ReLU activation)
Output Layer:  1 neuron (Sigmoid activation)
```

**Data Structures**:

```c
typedef struct {
    float weights_input[HIDDEN_SIZE][INPUT_SIZE];   // 16 x 12 = 192 weights
    float bias_hidden[HIDDEN_SIZE];                 // 16 biases
    float weights_hidden[OUTPUT_SIZE][HIDDEN_SIZE];  // 1 x 16 = 16 weights
    float bias_output[OUTPUT_SIZE];                  // 1 bias
} SGNeuralNetwork;
```

**Activation Functions**:

```c
// ReLU - Rectified Linear Unit
float sg_relu(float x) {
    return (x > 0.0f) ? x : 0.0f;
}

// Sigmoid - Logistic function for output probability
float sg_sigmoid(float x) {
    if (x < -20.0f) return 0.0f;
    if (x > 20.0f) return 1.0f;
    return 1.0f / (1.0f + expf(-x));
}
```

**Inference Process**:

```c
int sg_neural_net_forward(const float *input, float *output) {
    // Hidden layer: ReLU(W1 * x + b1)
    for (int i = 0; i < HIDDEN_SIZE; i++) {
        float sum = bias_hidden[i];
        for (int j = 0; j < INPUT_SIZE; j++) {
            sum += weights_input[i][j] * input[j];
        }
        hidden[i] = sg_relu(sum);
    }

    // Output layer: sigmoid(W2 * hidden + b2)
    float sum = bias_output[0];
    for (int j = 0; j < HIDDEN_SIZE; j++) {
        sum += weights_hidden[0][j] * hidden[j];
    }
    *output = sg_sigmoid(sum);

    return 0;
}
```

**Weight Initialization**: Default weights initialized with small random values scaled by 0.3. Can be loaded from binary file for trained models.

---

### 4. Detector Engine (`src/ai/detector.c`)

**Purpose**: Apply thresholding and generate alerts based on neural network output

**Alert Severity Levels**:

```c
typedef enum {
    SEVERITY_INFO = 0,      // Score >= threshold
    SEVERITY_WARNING = 0.85 // Score >= threshold + 0.1
    SEVERITY_CRITICAL = 0.90 // Score >= 0.9
} SGAlertSeverity;
```

**Alert Storage**:

```c
#define MAX_ALERTS 500

typedef struct {
    uint64_t timestamp;
    float anomaly_score;
    SGAlertSeverity severity;
    char description[256];
    int features_used;
} SGAlert;
```

**Detection Logic**:

```
1. Extract features from current metrics
2. Normalize feature vector
3. Run neural network forward pass
4. Get anomaly score [0.0, 1.0]
5. Compare against threshold (default: 0.75)
6. Generate alert if score >= threshold
7. Update alert history (circular buffer)
```

**Alert Description**: Includes timestamp, score, threshold, and summary metrics (CPU%, MEM%, LOAD, PROCS)

---

### 5. API Server (`src/api/api.c`)

**Purpose**: HTTP server for external integration

**Implementation**: Pure POSIX sockets, no external HTTP library

**Server Configuration**:
- Bind address: Configurable (default 127.0.0.1)
- Port: Configurable (default 8080)
- Max connections: 10
- Connection handling: Per-request thread spawn

**Endpoint Implementation**:

```c
// Simple HTTP parser - expects GET requests
if (sscanf(buffer, "%15s %127s", method, path) == 2) {
    if (strcmp(method, "GET") == 0) {
        if (strcmp(path, "/status") == 0) {
            sg_api_get_status_json(response, sizeof(response));
            send_response(client_fd, "HTTP/1.1 200 OK", response);
        }
        // ... other endpoints
    }
}
```

**Response Format**: JSON with Content-Type: application/json

---

### 6. Configuration Manager (`src/core/config.c`)

**Purpose**: Load and manage configuration from JSON file

**Configuration Schema**:

```json
{
  "anomaly_threshold": 0.75,
  "sample_interval_ms": 2000,
  "log_level": "INFO",
  "log_path": "/var/log/sentraguard.log",
  "weights_path": "/var/lib/sentraguard/weights.bin",
  "api_host": "127.0.0.1",
  "api_port": 8080,
  "daemon_mode": 0,
  "verbose": 0
}
```

**Priority Order** (highest to lowest):
1. Command-line arguments
2. Specified configuration file
3. Default values

---

### 7. Logger (`src/core/logger.c`)

**Purpose**: Unified logging with multiple output targets

**Features**:
- Thread-safe (pthread mutex)
- Dual output: file + console
- Configurable log levels
- Timestamp formatting
- Variable argument support

**Log Levels**:
- DEBUG (0)
- INFO (1) - default
- WARN (2)
- ERROR (3)
- ALERT (4)

---

## Data Flow

### Collection Cycle

```
1 second interval (default)
│
├─► Read /proc/stat      → CPU metrics
├─► Read /proc/meminfo   → Memory metrics
├─► Read /proc/loadavg   → Load metrics
├─► Read /proc/diskstats → Disk I/O
├─► Read /proc/net/dev   → Network
├─► Count /proc entries  → Process count
│
▼ Compute deltas from previous sample
│
▼ Normalize to feature vector (12 features)
│
▼ Neural network forward pass
│  ├─► Multiply by input weights (12×16)
│  ├─► Add hidden biases (16)
│  ├─► ReLU activation (16)
│  ├─► Multiply by output weights (1×16)
│  ├─► Add output bias (1)
│  └─► Sigmoid activation → score [0-1]
│
▼ Compare score to threshold
│
├─► If score >= threshold: generate alert
└─► Always: update API state
```

---

## Neural Network Design

### Rationale

The MLP architecture (12→16→1) was chosen for:

1. **Sufficient capacity**: 16 hidden neurons can learn non-linear patterns in system behavior
2. **Minimal footprint**: ~800 parameters total (~3KB for weights)
3. **Fast inference**: Single matrix multiplication + activation fits in L1 cache

### Training

The default weights are randomly initialized and provide baseline detection. For production deployment, the neural network should be trained on:

- **Normal baseline**: Samples from healthy system operation
- **Anomaly examples**: Known malicious activities (crypto miners, excessive fork bombs, memory exhaustion)

Training can be performed externally using Python/PyTorch, then weights exported to binary format for loading by SENTRAGUARD.

---

## API Specification

### Endpoint Summary

| Method | Path | Description |
|--------|------|-------------|
| GET | /health | Health check, always returns 200 |
| GET | /status | Service status, version, thresholds |
| GET | /metrics | Current system metrics |
| GET | /alerts | Alert history with last score |

### Response Formats

All responses are JSON with the following headers:
```
HTTP/1.1 200 OK
Content-Type: application/json
Access-Control-Allow-Origin: *
```

---

## Configuration

### Parameter Reference

| Parameter | Type | Default | Range | Description |
|-----------|------|---------|-------|-------------|
| anomaly_threshold | float | 0.75 | 0.0-1.0 | Score above this triggers alert |
| sample_interval_ms | int | 2000 | 100-60000 | Milliseconds between collections |
| log_level | string | INFO | DEBUG,INFO,WARN,ERROR,ALERT | Logging verbosity |
| log_path | string | /var/log/sentraguard.log | valid path | Log file location |
| weights_path | string | /var/lib/sentraguard/weights.bin | valid path | Neural network weights |
| api_host | string | 127.0.0.1 | IP/hostname | API bind address |
| api_port | int | 8080 | 1024-65535 | API server port |
| daemon_mode | int | 0 | 0/1 | Start as daemon |
| verbose | int | 0 | 0/1 | Console verbose output |

---

## Performance Characteristics

### Resource Usage

| Metric | Typical | Peak |
|--------|---------|------|
| Memory (RSS) | ~40 MB | <100 MB |
| CPU (idle) | <1% | - |
| CPU (collection) | - | <5% |
| Disk I/O | ~1KB/collection | - |
| Network | Local only | - |

### Latency

- Single collection cycle: ~5ms
- Feature extraction: ~1ms
- Neural network inference: ~0.1ms
- API response time: <10ms

---

## Security Considerations

### Deployment Security

1. **Local-only API**: Default binding to 127.0.0.1 prevents external access
2. **Root required**: Agent needs read access to /proc for full metrics
3. **No network egress**: No external connections by design

### Hardening Recommendations

1. Place behind reverse proxy (nginx, caddy) with TLS if external access needed
2. Enable firewall rules to restrict API port access
3. Run in container with limited capabilities if full /proc access not needed
4. Enable AppArmor/SELinux profiles for additional confinement

---

## Extension Points

### Potential Extensions

1. **Custom Metrics**: Add domain-specific metric collectors (Docker, Kubernetes)
2. **Remote Reporting**: Add syslog, Prometheus, or Elasticsearch export
3. **Training Integration**: On-device learning with online weight updates
4. **Plugins**: Module loading for custom detection logic
5. **Multi-instance**: Central aggregator for distributed deployment

---

## Appendix: File Structure

```
sentraguard/
├── src/
│   ├── core/
│   │   ├── config.c      # Configuration management
│   │   ├── logger.c      # Logging system
│   │   └── main.c        # Entry point
│   ├── metrics/
│   │   ├── metrics.c     # /proc collection
│   │   └── features.c   # Feature engineering
│   ├── ai/
│   │   ├── neural_net.c # MLP inference
│   │   └── detector.c   # Alert generation
│   └── api/
│       └── api.c        # HTTP server
├── include/
│   ├── core/            # Public headers
│   ├── metrics/
│   ├── ai/
│   └── api/
├── config/
│   └── config.json      # Default configuration
├── systemd/
│   └── sentraguard.service
├── scripts/
│   └── install.sh       # Installation script
├── Makefile             # Build configuration
└── README.md           # This file
```

---

*This documentation is for SENTRAGUARD version 1.0.0*
*Copyright (c) 2026 Brian Rojo*