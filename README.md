# SENTRAGUARD

**Lightweight AI Linux Security Monitoring Agent**

SENTRAGUARD is a production-grade security monitoring agent for Linux systems that detects anomalies in real-time using an embedded neural network. Designed for VPS, servers, and embedded systems with minimal resource footprint.

![Build Status](https://img.shields.io/badge/build-passing-green)
![License](https://img.shields.io/badge/license-Proprietary-blue)
![Platform](https://img.shields.io/badge/platform-Linux-important)

---

## Overview

SENTRAGUARD addresses the need for lightweight, zero-dependency security monitoring on Linux systems. Unlike heavyweight SIEM solutions that require significant infrastructure, SENTRAGUARD runs directly on the systems it monitors with a memory footprint under 100MB.

### What It Does

- **Real-time Metrics Collection**: Continuously monitors CPU, memory, load, processes, disk I/O, and network traffic
- **Anomaly Detection**: Uses an embedded MLP neural network to identify unusual system behavior
- **Alert Generation**: Maintains configurable thresholds and generates severity-ranked alerts
- **API Exposure**: Provides HTTP endpoints for integration with existing monitoring infrastructure

### Problem Solved

Traditional security monitoring requires:
- Heavy agents consuming 500MB+ RAM
- External ML frameworks (TensorFlow, PyTorch)
- Cloud connectivity
- Significant infrastructure overhead

SENTRAGUARD provides an alternative for environments where minimal footprint is critical, without sacrificing detection capability.

---

## Architecture

```
┌─────────────────────────────────────────────────────────┐
│                    SENTRAGUARD                           │
├─────────────────────────────────────────────────────────┤
│  ┌─────────────┐  ┌─────────────┐  ┌─────────────┐     │
│  │   API      │  │  Detector   │  │  Config     │     │
│  │   Server   │  │   Engine    │  │   Manager   │     │
│  └─────────────┘  └─────────────┘  └─────────────┘     │
│         │                │                             │
│         │        ┌────────┴────────┐                    │
│         │        │   Neural Net   │                    │
│         │        │   (MLP 12x16x1)│                    │
│         │        └────────┬────────┘                    │
│         │                │                             │
│  ┌──────┴────────────────┴──────────────┐             │
│  │          Feature Engineering         │             │
│  └──────────────────┬───────────────────┘             │
│                     │                                  │
│  ┌─────────────────┴──────────────────┐             │
│  │      Metrics Collector             │             │
│  │  /proc/stat, /proc/meminfo, etc.   │             │
│  └────────────────────────────────────┘             │
└─────────────────────────────────────────────────────────┘
```

### Components

| Component | Responsibility |
|-----------|----------------|
| Metrics Collector | Reads system metrics from /proc filesystem |
| Feature Engineering | Normalizes metrics into feature vectors |
| Neural Network | Forward pass inference for anomaly scoring |
| Detector Engine | Applies thresholds and generates alerts |
| API Server | HTTP endpoints for external access |
| Config Manager | JSON-based configuration handling |

---

## Installation

### Prerequisites

- Linux kernel 3.0+ with /proc filesystem
- GCC 11+ or compatible C11 compiler
- POSIX-compliant system (tested on Debian, Ubuntu, CentOS)

### Quick Start

```bash
# Clone and build
git clone https://github.com/sentraguard/sentraguard.git
cd sentraguard
make

# Run with default configuration
sudo ./bin/sentraguard -v
```

### Production Installation

```bash
# Run installation script
sudo ./scripts/install.sh

# Start as systemd service
sudo systemctl start sentraguard

# Enable on boot
sudo systemctl enable sentraguard
```

The installation script:
- Compiles the binary with `-O3 -march=native` optimization
- Installs to `/usr/local/bin/sentraguard`
- Creates configuration at `/etc/sentraguard/config.json`
- Installs systemd service (if available)

---

## Usage

### Command Line Options

```
sentraguard [OPTIONS]

Options:
  -c <config>   Path to configuration file (default: /etc/sentraguard/config.json)
  -d             Run as daemon (background)
  -v             Verbose output
  -h             Show help

Examples:
  sentraguard -v                              # Run foreground with verbose
  sentraguard -d -c /path/to/config.json       # Daemon mode with custom config
  sentraguard -h                               # Show help
```

### Configuration

Default configuration file (`/etc/sentraguard/config.json`):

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

| Parameter | Type | Default | Description |
|-----------|------|---------|-------------|
| anomaly_threshold | float | 0.75 | Score above this triggers alert (0.0-1.0) |
| sample_interval_ms | int | 2000 | Milliseconds between metric collections |
| log_level | string | INFO | DEBUG, INFO, WARN, ERROR, ALERT |
| log_path | string | /var/log/sentraguard.log | Path to log file |
| weights_path | string | /var/lib/sentraguard/weights.bin | Neural network weights file |
| api_host | string | 127.0.0.1 | API server bind address |
| api_port | int | 8080 | API server port |
| daemon_mode | int | 0 | Run as daemon on startup |
| verbose | int | 0 | Enable verbose console output |

---

## API Reference

SENTRAGUARD exposes a JSON HTTP API for external integration.

### Endpoints

#### GET /health

Health check endpoint.

```bash
curl http://127.0.0.1:8080/health
```

Response:
```json
{"status":"ok","timestamp":1778094602}
```

#### GET /status

System status and configuration.

```bash
curl http://127.0.0.1:8080/status
```

Response:
```json
{
  "service":"SENTRAGUARD",
  "version":"1.0.0",
  "status":"running",
  "timestamp":1778094602,
  "anomaly_threshold":0.75,
  "last_anomaly_score":0.5000,
  "alert_count":0,
  "api_port":8080
}
```

#### GET /metrics

Current system metrics.

```bash
curl http://127.0.0.1:8080/metrics
```

Response:
```json
{
  "timestamp":1778094602,
  "cpu":{"user":5.2,"system":2.1,"idle":92.7},
  "memory":{"total":8589934592,"used":4294967296,"available":4294967296,"percent":50.0},
  "load":{"1min":0.45,"5min":0.32,"15min":0.28},
  "processes":142,
  "disk":{"read_bytes":1048576,"write_bytes":524288},
  "network":{"rx_bytes":1048576,"tx_bytes":524288}
}
```

#### GET /alerts

Alert history.

```bash
curl http://127.0.0.1:8080/alerts
```

Response:
```json
{
  "alerts":[
    {
      "timestamp":1778094602,
      "score":0.82,
      "severity":"WARNING",
      "description":"Anomaly: 0.82 (threshold: 0.75)"
    }
  ],
  "count":1,
  "last_score":0.82
}
```

---

## Use Cases

### 1. VPS Security Monitoring

Deploy SENTRAGUARD on cloud VPS instances to detect:
- Cryptocurrency mining activity (high CPU usage patterns)
- Brute force attempts (process spawn rate spikes)
- Memory exhaustion attacks

### 2. Container Host Monitoring

Run as a sidecar or host agent on container platforms to detect:
- Container escape attempts
- Resource exhaustion
- Abnormal network traffic

### 3. IoT/Embedded Security

Deploy on embedded Linux systems (Raspberry Pi, industrial controllers) for:
- Baseline anomaly detection with minimal resource usage
- Standalone operation without cloud connectivity

### 4. DevSecOps Pipeline Integration

Integrate with CI/CD pipelines:
- Deploy as part of infrastructure provisioning
- Validate system state post-deployment
- Alert on anomalous conditions

---

## Performance

Typical resource usage on a modern Linux system:

| Resource | Usage |
|----------|-------|
| RAM | ~40 MB |
| CPU | <1% on idle, <5% during collection |
| Disk I/O | Minimal (~1KB per collection cycle) |
| Network | Negligible (local API only) |

The agent uses static memory allocation with no runtime malloc calls, making it suitable for long-running deployment without memory fragmentation concerns.

---

## Security Considerations

- **Local API Only**: API binds to 127.0.0.1 by default; expose via reverse proxy for external access
- **Privileged Access**: Requires read access to /proc filesystem; runs as root for full metric collection
- **No Network Egress**: Agent does not make external connections; all data remains local
- **Audit Trail**: Logs provide forensic capability for incident investigation

---

## Troubleshooting

### Agent Not Collecting Metrics

```bash
# Verify /proc is accessible
ls -la /proc/stat /proc/meminfo

# Check logs
tail -f /var/log/sentraguard.log
```

### API Not Responding

```bash
# Check if port is bound
ss -tlnp | grep 8080

# Check service status
systemctl status sentraguard
```

### High CPU Usage

```bash
# Reduce sample interval in config.json
# Increase from 2000ms to 5000ms
```

---

## Support

- **Issues**: Report bugs and feature requests via GitHub Issues
- **Discussions**: Use GitHub Discussions for questions
- **Security**: For security vulnerabilities, contact maintainer directly

---

## License

See LICENSE file for commercial licensing terms.

---

## Contact

**Author**: Brian Rojo
**Project**: SentraGuard
**Version**: 1.0.0

For commercial support and licensing inquiries, contact the maintainer.