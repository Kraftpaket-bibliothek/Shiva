#include <stdlib.h>
#include <stdlib.h>
#include <math.h>
#include <string.h>

//Defining all the necessary parameter class. We will have our own datatype using typedef
#include <stdio.h>
#include <stdlib.h>
#include <math.h>
#include <string.h>

typedef struct {
    // Dimensions & Hyperparameters
    int vocabulary_size;
    int model_embedding_dimension;        
    int feed_forward_hidden_dimension;   
    int thinking_token_count;             
    int maximum_recurrence_steps;         
    int output_classification_count;      

    // Embedding Matrices
    float *token_embedding_matrix;        
    float *thinking_embedding_matrix;     
    float *recurrence_step_embedding_matrix; 

    // Shared Encoder Layer Weights (Single-head self-attention + FFN)
    float *attention_query_weight_matrix; 
    float *attention_key_weight_matrix;   
    float *attention_value_weight_matrix; 
    float *attention_output_weight_matrix;

    float *attention_layer_norm_gamma;    // [model_embedding_dimension]
    float *attention_layer_norm_beta;     // [model_embedding_dimension]

    float *feed_forward_first_layer_weights;  // [model_embedding_dimension * feed_forward_hidden_dimension]
    float *feed_forward_first_layer_bias;     // [feed_forward_hidden_dimension]
    float *feed_forward_second_layer_weights; // [feed_forward_hidden_dimension * model_embedding_dimension]
    float *feed_forward_second_layer_bias;    // [model_embedding_dimension]

    float *feed_forward_layer_norm_gamma; // [model_embedding_dimension]
    float *feed_forward_layer_norm_beta;  // [model_embedding_dimension]

    float *halting_mechanism_weight_vector; // [model_embedding_dimension]
    float *halting_mechanism_bias_scalar;   // [1]
    float *classification_head_weights;     // [model_embedding_dimension * output_classification_count]
    float *classification_head_bias;        // [output_classification_count]

} ReasoningEncoder;

//Build the encoder model

// Helper to allocate and Xavier-initialize weights
float* alloc_xavier(int rows, int cols) {
    int size = rows * cols;
    float *ptr = (float*)malloc(size * sizeof(float));
    float scale = sqrtf(2.0f / (float)(rows + cols));
    for (int i = 0; i < size; i++) {
        float r = ((float)rand() / (float)RAND_MAX) * 2.0f - 1.0f;
        ptr[i] = r * scale;
    }
    return ptr;
}

float* alloc_const(int size, float val) {
    float *ptr = (float*)malloc(size * sizeof(float));
    for (int i = 0; i < size; i++) ptr[i] = val;
    return ptr;
}

ReasoningEncoder* create_reasoning_encoder(
    int vocab_size, int d_model, int d_ff, 
    int think_tokens, int max_steps, int num_classes
) {
    ReasoningEncoder *model = (ReasoningEncoder*)malloc(sizeof(ReasoningEncoder));
    
    model->vocabulary_size = vocab_size;
    model->model_embedding_dimension = d_model;
    model->feed_forward_hidden_dimension = d_ff;
    model->thinking_token_count = think_tokens;
    model->maximum_recurrence_steps = max_steps;
    model->output_classification_count = num_classes;

    // Embeddings
    model->token_embedding_matrix = alloc_xavier(vocab_size, d_model);
    model->thinking_embedding_matrix = alloc_xavier(think_tokens, d_model);
    model->recurrence_step_embedding_matrix = alloc_xavier(max_steps, d_model);

    // Self-Attention Weights
    model->attention_query_weight_matrix = alloc_xavier(d_model, d_model);
    model->attention_key_weight_matrix = alloc_xavier(d_model, d_model);
    model->attention_value_weight_matrix = alloc_xavier(d_model, d_model);
    model->attention_output_weight_matrix = alloc_xavier(d_model, d_model);

    model->attention_layer_norm_gamma = alloc_const(d_model, 1.0f);
    model->attention_layer_norm_beta = alloc_const(d_model, 0.0f);

    // Feed-Forward Weights
    model->feed_forward_first_layer_weights = alloc_xavier(d_model, d_ff);
    model->feed_forward_first_layer_bias = alloc_const(d_ff, 0.0f);
    model->feed_forward_second_layer_weights = alloc_xavier(d_ff, d_model);
    model->feed_forward_second_layer_bias = alloc_const(d_model, 0.0f);

    model->feed_forward_layer_norm_gamma = alloc_const(d_model, 1.0f);
    model->feed_forward_layer_norm_beta = alloc_const(d_model, 0.0f);

    // Halting & Classification Heads
    model->halting_mechanism_weight_vector = alloc_xavier(d_model, 1);
    // Initialize halting bias slightly negative (e.g., -1.0) so it doesn't halt immediately on step 0
    model->halting_mechanism_bias_scalar = alloc_const(1, -1.0f); 
    
    model->classification_head_weights = alloc_xavier(d_model, num_classes);
    model->classification_head_bias = alloc_const(num_classes, 0.0f);

    return model;
}

void free_reasoning_encoder(ReasoningEncoder *model) {
    if (!model) return;
    free(model->token_embedding_matrix);
    free(model->thinking_embedding_matrix);
    free(model->recurrence_step_embedding_matrix);
    free(model->attention_query_weight_matrix);
    free(model->attention_key_weight_matrix);
    free(model->attention_value_weight_matrix);
    free(model->attention_output_weight_matrix);
    free(model->attention_layer_norm_gamma);
    free(model->attention_layer_norm_beta);
    free(model->feed_forward_first_layer_weights);
    free(model->feed_forward_first_layer_bias);
    free(model->feed_forward_second_layer_weights);
    free(model->feed_forward_second_layer_bias);
    free(model->feed_forward_layer_norm_gamma);
    free(model->feed_forward_layer_norm_beta);
    free(model->halting_mechanism_weight_vector);
    free(model->halting_mechanism_bias_scalar);
    free(model->classification_head_weights);
    free(model->classification_head_bias);
    free(model);
}

//All mathematical functions

void matrix_multiply(float *C, const float *A, const float *B, int M, int K, int N) {
    memset(C, 0, M * N * sizeof(float)); //-----> !!!
    for (int i = 0; i < M; i++) {
        for (int k = 0; k < K; k++) {
            float a_ik = A[i * K + k];
            for (int j = 0; j < N; j++) {
                C[i * N + j] += a_ik * B[k * N + j];
            }
        }
    }
}

void apply_layer_norm(float *out, const float *x, const float *gamma, const float *beta, int rows, int d) {
    for (int i = 0; i < rows; i++) {
        const float *row = x + i * d;
        float *out_row = out + i * d;
        
        float mean = 0.0f;
        for (int j = 0; j < d; j++) mean += row[j];
        mean /= (float)d;

        float var = 0.0f;
        for (int j = 0; j < d; j++) {
            float diff = row[j] - mean;
            var += diff * diff;
        }
        float inv_std = 1.0f / sqrtf(var / (float)d + 1e-5f);

        for (int j = 0; j < d; j++) {
            out_row[j] = ((row[j] - mean) * inv_std) * gamma[j] + beta[j];
        }
    }
}

void apply_softmax(float *x, int rows, int cols) {
    for (int i = 0; i < rows; i++) {
        float *row = x + i * cols;
        float max_val = row[0];
        for (int j = 1; j < cols; j++) {
            if (row[j] > max_val) max_val = row[j];
        }
        float sum = 0.0f;
        for (int j = 0; j < cols; j++) {
            row[j] = expf(row[j] - max_val);
            sum += row[j];
        }
        for (int j = 0; j < cols; j++) row[j] /= sum;
    }
}

float gelu_activation(float x) {
    return 0.5f * x * (1.0f + tanhf(0.79788456f * (x + 0.044715f * x * x * x)));//----> !!
}

float sigmoid_activation(float x) {
    return 1.0f / (1.0f + expf(-x));
}





