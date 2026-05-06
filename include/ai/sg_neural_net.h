#ifndef SG_NEURAL_NET_H
#define SG_NEURAL_NET_H

#include "core/sg_config.h"

#define INPUT_SIZE  NETWORK_INPUT_SIZE
#define HIDDEN_SIZE NETWORK_HIDDEN_SIZE
#define OUTPUT_SIZE NETWORK_OUTPUT_SIZE

typedef struct {
    float weights_input[HIDDEN_SIZE][INPUT_SIZE];
    float bias_hidden[HIDDEN_SIZE];
    float weights_hidden[OUTPUT_SIZE][HIDDEN_SIZE];
    float bias_output[OUTPUT_SIZE];
} SGNeuralNetwork;

typedef struct {
    float input[INPUT_SIZE];
    float hidden[HIDDEN_SIZE];
    float output[OUTPUT_SIZE];
    int loaded;
} SGNeuralNetworkState;

extern SGNeuralNetwork g_network;
extern SGNeuralNetworkState g_net_state;

int sg_neural_net_init(void);
int sg_neural_net_load_weights(const char *path);
int sg_neural_net_save_weights(const char *path);
int sg_neural_net_forward(const float *input, float *output);
void sg_neural_net_print_weights(void);

float sg_relu(float x);
float sg_sigmoid(float x);

#endif