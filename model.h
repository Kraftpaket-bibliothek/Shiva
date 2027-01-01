#ifndef MODEL_H
#define MODEL_H

#include <stddef.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

typedef struct {
    // Dimensions & Hyperparameters
    int sensor_feature_dimension;
    int model_embedding_dimension;
    int feed_forward_hidden_dimension;
    int thinking_token_count;
    int max_sequence_length;
    int maximum_recurrence_steps;
    int output_classification_count;

    // Input Projection & Embedding Matrices (continuous sensor frames, no tokenizer)
    float *sensor_input_projection_weights;  // [sensor_feature_dimension * d]
    float *sensor_input_projection_bias;     // [d]
    float *position_embedding_matrix;        // [max_sequence_length * d]
    float *thinking_embedding_matrix;        // [thinking_token_count * d]
    float *recurrence_step_embedding_matrix; // [maximum_recurrence_steps * d]

    // Shared Encoder Layer Weights (Single-head self-attention + FFN)
    // Fused [W_q | W_k | W_v] with shape [d * 3d].
    // The W_q slice (columns [0..d)) is pre-scaled by 1/sqrt(d) at init/load time.
    float *attention_qkv_weight_matrix;      // [d * 3d]
    float *attention_output_weight_matrix;   // [d * d]

    float *attention_layer_norm_gamma;       // [d]
    float *attention_layer_norm_beta;        // [d]

    float *feed_forward_first_layer_weights;  // [d * d_ff]
    float *feed_forward_first_layer_bias;     // [d_ff]
    float *feed_forward_second_layer_weights; // [d_ff * d]
    float *feed_forward_second_layer_bias;    // [d]

    float *feed_forward_layer_norm_gamma;    // [d]
    float *feed_forward_layer_norm_beta;     // [d]

    float *halting_mechanism_weight_vector;  // [d]
    float *halting_mechanism_bias_scalar;    // [1]
    float *classification_head_weights;      // [d * output_classification_count]
    float *classification_head_bias;         // [output_classification_count]
} ReasoningEncoder;

// Pre-allocated scratch workspace so inference performs zero heap allocations.
typedef struct {
    int max_total_len;
    int d;
    int d_ff;

    float *state;             // [max_total_len * d]
    float *attn_norm_out;     // [max_total_len * d]
    float *accumulated_state; // [max_total_len * d]

    float *qkv_buf;           // [max_total_len * 3d] (reused as proj_out after attn)
    float *attn_out;          // [max_total_len * d]  (reused as ffn_out in FFN)
    float *scores;            // [max_total_len * max_total_len]
    float *ffn_hidden;        // [max_total_len * d_ff]
} ReasoningWorkspace;

// Model lifecycle
ReasoningEncoder* create_reasoning_encoder(
    int sensor_dim,
    int d_model,
    int d_ff,
    int think_tokens,
    int max_seq_len,
    int max_steps,
    int num_classes
);
ReasoningEncoder* load_reasoning_encoder_from_memory(const uint8_t *data, size_t size);
ReasoningEncoder* load_reasoning_encoder_from_file(const char *path);
int save_reasoning_encoder_to_file(const ReasoningEncoder *model, const char *path);
void free_reasoning_encoder(ReasoningEncoder *model);

// Scratch workspace lifecycle
ReasoningWorkspace* create_reasoning_workspace(const ReasoningEncoder *model);
void free_reasoning_workspace(ReasoningWorkspace *ws);

// Inference: returns 0 on success, -1 on invalid arguments or dimension mismatch.
// input_sensors has shape [seq_len x sensor_feature_dimension] (row-major).
int forward_reasoning_encoder(
    const ReasoningEncoder *model,
    ReasoningWorkspace *ws,
    const float *input_sensors,
    int seq_len,
    float *out_logits,
    float halting_threshold
);

#ifdef __cplusplus
}
#endif

#endif // MODEL_H
