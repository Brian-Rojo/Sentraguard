.PHONY: all clean install run test help

CC = gcc
CFLAGS = -Wall -Wextra -std=c11 -O3 -march=native -pipe
LDFLAGS = -lpthread -lm

SRC_DIR = src
INC_DIR = include
BUILD_DIR = build
BIN_DIR = bin

SOURCES_CORE = $(wildcard $(SRC_DIR)/core/*.c)
SOURCES_METRICS = $(wildcard $(SRC_DIR)/metrics/*.c)
SOURCES_AI = $(wildcard $(SRC_DIR)/ai/*.c)
SOURCES_API = $(wildcard $(SRC_DIR)/api/*.c)

SOURCES = $(SOURCES_CORE) $(SOURCES_METRICS) $(SOURCES_AI) $(SOURCES_API)
OBJECTS = $(SOURCES:$(SRC_DIR)/%.c=$(BUILD_DIR)/%.o)
TARGET = $(BIN_DIR)/sentraguard

all: $(TARGET)

$(BUILD_DIR)/%.o: $(SRC_DIR)/%.c | $(BUILD_DIR)
	@echo "Compiling: $<"
	$(CC) $(CFLAGS) -I$(INC_DIR) -c $< -o $@

$(TARGET): $(OBJECTS) | $(BIN_DIR)
	@echo "Linking: $@"
	$(CC) $(OBJECTS) -o $@ $(LDFLAGS)
	@echo "Build complete: $@ (size: $$(ls -lh $@ | awk '{print $$5}'))"
	@echo ""
	@echo "Run: ./$(TARGET) [-d] [-v] [-c config.json]"

$(BUILD_DIR):
	mkdir -p $(BUILD_DIR)/core $(BUILD_DIR)/metrics $(BUILD_DIR)/ai $(BUILD_DIR)/api

$(BIN_DIR):
	mkdir -p $(BIN_DIR)

clean:
	rm -rf $(BUILD_DIR) $(BIN_DIR)
	@echo "Clean complete"

install: $(TARGET)
	@echo "Installing SENTRAGUARD..."
	install -Dm755 $(TARGET) /usr/local/bin/sentraguard
	install -Dm644 config/config.json /etc/sentraguard/config.json
	install -Dm644 systemd/sentraguard.service /etc/systemd/system/sentraguard.service
	@echo "Installation complete!"

uninstall:
	rm -f /usr/local/bin/sentraguard
	rm -f /etc/sentraguard/config.json
	rm -f /etc/systemd/system/sentraguard.service
	@echo "Uninstall complete"

run: $(TARGET)
	@echo "Starting SENTRAGUARD..."
	./$(TARGET) -v

test: $(TARGET)
	@echo "Running tests..."
	./$(TARGET) -v &
	sleep 3
	@curl -s http://127.0.0.1:8080/health && echo ""
	@curl -s http://127.0.0.1:8080/status && echo ""
	@curl -s http://127.0.0.1:8080/metrics && echo ""
	@curl -s http://127.0.0.1:8080/alerts && echo ""
	@pkill sentraguard 2>/dev/null || true

help:
	@echo "SENTRAGUARD Makefile Options:"
	@echo "  make all       - Build the complete system"
	@echo "  make clean     - Remove build artifacts"
	@echo "  make install   - Install to system (requires root)"
	@echo "  make run       - Run with verbose output"
	@echo "  make test      - Run integration tests"
	@echo "  make uninstall - Remove from system"
	@echo "  make help      - Show this help message"