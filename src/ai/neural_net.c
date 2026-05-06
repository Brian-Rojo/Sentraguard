#define _GNU_SOURCE

#include "ai/sg_neural_net.h"
#include "core/sg_logger.h"
#include <stdio.h>
#include <string.h>
#include <math.h>

SGNeuralNetwork g_network;
SGNeuralNetworkState g_net_state;

float sg_relu(float x) {
    return (x > 0.0f) ? x : 0.0f;
}

float sg_sigmoid(float x) {
    if (x < -20.0f) return 0.0f;
    if (x > 20.0f) return 1.0f;
    return 1.0f / (1.0f + expf(-x));
}

static void initialize_default_weights(void) {
    for (int i = 0; i < HIDDEN_SIZE; i++) {
        g_network.bias_hidden[i] = 0.0f;
        for (int j = 0; j < INPUT_SIZE; j++) {
            g_network.weights_input[i][j] = (((float)((i * j + j) % 256) / 128.0f) - 1.0f) * 0.3f;
        }
    }

    for (int i = 0; i < OUTPUT_SIZE; i++) {
        g_network.bias_output[i] = 0.0f;
        for (int j = 0; j < HIDDEN_SIZE; j++) {
            g_network.weights_hidden[i][j] = (((float)((i * j + j * 2) % 256) / 128.0f) - 1.0f) * 0.3f;
        }
    }

    sg_logger_log(LOG_LEVEL_INFO, "Neural network initialized with default weights");
}

int sg_neural_net_init(void) {
    memset(&g_network, 0, sizeof(SGNeuralNetwork));
    memset(&g_net_state, 0, sizeof(SGNeuralNetworkState));
    g_net_state.loaded = 0;

    initialize_default_weights();
    g_net_state.loaded = 1;

    return 0;
}

int sg_neural_net_load_weights(const char *path) {
    FILE *fp = fopen(path, "rb");
    if (!fp) {
        sg_logger_log(LOG_LEVEL_WARN, "Could not load weights from %s, using defaults", path);
        return -1;
    }

    size_t read_size = fread(&g_network, sizeof(SGNeuralNetwork), 1, fp);
    fclose(fp);

    if (read_size != 1) {
        sg_logger_log(LOG_LEVEL_ERROR, "Failed to read weights from %s", path);
        return -1;
    }

    g_net_state.loaded = 1;
    sg_logger_log(LOG_LEVEL_INFO, "Neural network weights loaded from %s", path);
    return 0;
}

int sg_neural_net_save_weights(const char *path) {
    FILE *fp = fopen(path, "wb");
    if (!fp) {
        sg_logger_log(LOG_LEVEL_ERROR, "Could not save weights to %s", path);
        return -1;
    }

    fwrite(&g_network, sizeof(SGNeuralNetwork), 1, fp);
    fclose(fp);

    sg_logger_log(LOG_LEVEL_INFO, "Neural network weights saved to %s", path);
    return 0;
}

int sg_neural_net_forward(const float *input, float *output) {
    if (!input || !output) return -1;

    if (!g_net_state.loaded) {
        sg_logger_log(LOG_LEVEL_ERROR, "Neural network not initialized");
        return -1;
    }

    for (int i = 0; i < INPUT_SIZE; i++) {
        g_net_state.input[i] = input[i];
    }

    for (int i = 0; i < HIDDEN_SIZE; i++) {
        float sum = g_network.bias_hidden[i];
        for (int j = 0; j < INPUT_SIZE; j++) {
            sum += g_network.weights_input[i][j] * input[j];
        }
        g_net_state.hidden[i] = sg_relu(sum);
    }

    for (int i = 0; i < OUTPUT_SIZE; i++) {
        float sum = g_network.bias_output[i];
        for (int j = 0; j < HIDDEN_SIZE; j++) {
            sum += g_network.weights_hidden[i][j] * g_net_state.hidden[j];
        }
        g_net_state.output[i] = sg_sigmoid(sum);
        output[i] = g_net_state.output[i];
    }

    return 0;
}

void sg_neural_net_print_weights(void) {
    sg_logger_log(LOG_LEVEL_DEBUG, "=== Neural Network Weights ===");
    sg_logger_log(LOG_LEVEL_DEBUG, "Architecture: %d x %d x %d", INPUT_SIZE, HIDDEN_SIZE, OUTPUT_SIZE);
}