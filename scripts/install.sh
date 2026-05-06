#!/bin/bash
set -e

echo "=============================================="
echo "  SENTRAGUARD 1.0 Installation Script"
echo "  Lightweight AI Security Monitoring Agent"
echo "=============================================="

SENTRAGUARD_ROOT="$(cd "$(dirname "$0")/.." && pwd)"
INSTALL_PREFIX="${INSTALL_PREFIX:-/usr/local}"

echo "[*] Installation root: $INSTALL_PREFIX"

if [ "$EUID" -ne 0 ]; then
    echo "[!] Running as non-root. Use sudo or run as root."
fi

echo "[*] Creating directories..."
mkdir -p "$INSTALL_PREFIX/bin" 2>/dev/null || true
mkdir -p /etc/sentraguard 2>/dev/null || true
mkdir -p /var/lib/sentraguard 2>/dev/null || true
mkdir -p /var/log 2>/dev/null || true
mkdir -p /var/run 2>/dev/null || true

echo "[*] Compiling SENTRAGUARD..."
cd "$SENTRAGUARD_ROOT"
make clean 2>/dev/null || true
make all

echo "[*] Installing binary..."
install -Dm755 "$SENTRAGUARD_ROOT/bin/sentraguard" "$INSTALL_PREFIX/bin/sentraguard"
chmod +x "$INSTALL_PREFIX/bin/sentraguard"

echo "[*] Installing configuration..."
if [ ! -f /etc/sentraguard/config.json ]; then
    install -Dm644 "$SENTRAGUARD_ROOT/config/config.json" /etc/sentraguard/config.json
    echo "[*] Default configuration installed"
else
    echo "[*] Configuration already exists"
fi

echo "[*] Creating weights file..."
if [ ! -f /var/lib/sentraguard/weights.bin ]; then
    touch /var/lib/sentraguard/weights.bin
    echo "[*] Default weights file created"
fi

if [ -d /run/systemd/system ]; then
    echo "[*] Installing systemd service..."
    install -Dm644 "$SENTRAGUARD_ROOT/systemd/sentraguard.service" /etc/systemd/system/sentraguard.service
    systemctl daemon-reload 2>/dev/null || true
    echo "[*] systemd service installed"
fi

echo "[*] Setting permissions..."
chmod 755 "$INSTALL_PREFIX/bin/sentraguard" 2>/dev/null || true
chmod 644 /etc/sentraguard/config.json 2>/dev/null || true
touch /var/log/sentraguard.log 2>/dev/null || true
chmod 644 /var/log/sentraguard.log 2>/dev/null || true

echo ""
echo "=============================================="
echo "  Installation Complete!"
echo "=============================================="
echo ""
echo "To start SENTRAGUARD:"
echo "  Manual: $INSTALL_PREFIX/bin/sentraguard -v"
echo "  Systemd: systemctl start sentraguard"
echo ""
echo "API Endpoints:"
echo "  http://127.0.0.1:8080/health"
echo "  http://127.0.0.1:8080/status"
echo "  http://127.0.0.1:8080/metrics"
echo "  http://127.0.0.1:8080/alerts"
echo ""
echo "Configuration: /etc/sentraguard/config.json"
echo "Logs: /var/log/sentraguard.log"
echo ""

if [ -d /run/systemd/system ]; then
    read -p "Start SENTRAGUARD now? (y/n): " -n 1 -r
    echo
    if [[ $REPLY =~ ^[Yy]$ ]]; then
        systemctl start sentraguard
        echo "SENTRAGUARD started!"
    fi
fi