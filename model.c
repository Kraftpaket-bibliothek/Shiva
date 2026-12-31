#include <stdlib.h>
#include <math.h>
#include <string.h>
#include <stdio.h>

#define MATMUL_TILE_SIZE 32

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

// Forward declarations
void free_reasoning_encoder(ReasoningEncoder *model);
void free_reasoning_workspace(ReasoningWorkspace *ws);

// Build the encoder model

// Helper to allocate and Xavier/Glorot uniform-initialize weights: U(-a, a), a = sqrt(6 / (rows + cols))
float* alloc_xavier(int rows, int cols) {
    if (rows <= 0 || cols <= 0) return NULL;
    size_t size = (size_t)rows * (size_t)cols;
    float *ptr = (float *)malloc(size * sizeof(float));
    if (!ptr) return NULL;

    float scale = sqrtf(6.0f / (float)(rows + cols));
    for (size_t i = 0; i < size; i++) {
        float r = ((float)rand() / (float)RAND_MAX) * 2.0f - 1.0f;
        ptr[i] = r * scale;
    }
    return ptr;
}

float* alloc_const(int size, float val) {
    if (size <= 0) return NULL;
    float *ptr = (float *)malloc((size_t)size * sizeof(float));
    if (!ptr) return NULL;

    for (int i = 0; i < size; i++) ptr[i] = val;
    return ptr;
}

ReasoningEncoder* create_reasoning_encoder(
    int sensor_dim, int d_model, int d_ff,
    int think_tokens, int max_seq_len, int max_steps, int num_classes
) {
    if (sensor_dim <= 0 || d_model <= 0 || d_ff <= 0 ||
        think_tokens <= 0 || max_seq_len <= 0 || max_steps <= 0 || num_classes <= 0) {
        return NULL;
    }

    ReasoningEncoder *model = (ReasoningEncoder *)calloc(1, sizeof(ReasoningEncoder));
    if (!model) return NULL;

    model->sensor_feature_dimension = sensor_dim;
    model->model_embedding_dimension = d_model;
    model->feed_forward_hidden_dimension = d_ff;
    model->thinking_token_count = think_tokens;
    model->max_sequence_length = max_seq_len;
    model->maximum_recurrence_steps = max_steps;
    model->output_classification_count = num_classes;

    // Sensor input projection & embeddings
    model->sensor_input_projection_weights = alloc_xavier(sensor_dim, d_model);
    model->sensor_input_projection_bias = alloc_const(d_model, 0.0f);
    model->position_embedding_matrix = alloc_xavier(max_seq_len, d_model);
    model->thinking_embedding_matrix = alloc_xavier(think_tokens, d_model);
    model->recurrence_step_embedding_matrix = alloc_xavier(max_steps, d_model);

    // Self-Attention Weights (fused [W_q | W_k | W_v] + output projection)
    model->attention_qkv_weight_matrix = alloc_xavier(d_model, 3 * d_model);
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
    // Initialize halting bias slightly negative so it doesn't halt immediately on step 0
    model->halting_mechanism_bias_scalar = alloc_const(1, -1.0f);

    model->classification_head_weights = alloc_xavier(d_model, num_classes);
    model->classification_head_bias = alloc_const(num_classes, 0.0f);

    if (!model->sensor_input_projection_weights || !model->sensor_input_projection_bias ||
        !model->position_embedding_matrix ||
        !model->thinking_embedding_matrix || !model->recurrence_step_embedding_matrix ||
        !model->attention_qkv_weight_matrix || !model->attention_output_weight_matrix ||
        !model->attention_layer_norm_gamma || !model->attention_layer_norm_beta ||
        !model->feed_forward_first_layer_weights || !model->feed_forward_first_layer_bias ||
        !model->feed_forward_second_layer_weights || !model->feed_forward_second_layer_bias ||
        !model->feed_forward_layer_norm_gamma || !model->feed_forward_layer_norm_beta ||
        !model->halting_mechanism_weight_vector || !model->halting_mechanism_bias_scalar ||
        !model->classification_head_weights || !model->classification_head_bias) {
        free_reasoning_encoder(model);
        return NULL;
    }

    // Pre-scale the W_q slice (columns [0..d_model)) by 1 / sqrt(d_model)
    float q_scale = 1.0f / sqrtf((float)d_model);
    int qkv_cols = 3 * d_model;
    for (int i = 0; i < d_model; i++) {
        float *row = &model->attention_qkv_weight_matrix[i * qkv_cols];
        for (int j = 0; j < d_model; j++) {
            row[j] *= q_scale;
        }
    }

    return model;
}

void free_reasoning_encoder(ReasoningEncoder *model) {
    if (!model) return;
    free(model->sensor_input_projection_weights);
    free(model->sensor_input_projection_bias);
    free(model->position_embedding_matrix);
    free(model->thinking_embedding_matrix);
    free(model->recurrence_step_embedding_matrix);
    free(model->attention_qkv_weight_matrix);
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

ReasoningWorkspace* create_reasoning_workspace(const ReasoningEncoder *model) {
    if (!model) return NULL;
    ReasoningWorkspace *ws = (ReasoningWorkspace *)calloc(1, sizeof(ReasoningWorkspace));
    if (!ws) return NULL;

    int max_total_len = model->thinking_token_count + model->max_sequence_length;
    int d = model->model_embedding_dimension;
    int d_ff = model->feed_forward_hidden_dimension;

    ws->max_total_len = max_total_len;
    ws->d = d;
    ws->d_ff = d_ff;

    ws->state             = (float *)malloc((size_t)max_total_len * (size_t)d * sizeof(float));
    ws->attn_norm_out     = (float *)malloc((size_t)max_total_len * (size_t)d * sizeof(float));
    ws->accumulated_state = (float *)malloc((size_t)max_total_len * (size_t)d * sizeof(float));
    ws->qkv_buf           = (float *)malloc((size_t)max_total_len * 3 * (size_t)d * sizeof(float));
    ws->attn_out          = (float *)malloc((size_t)max_total_len * (size_t)d * sizeof(float));
    ws->scores            = (float *)malloc((size_t)max_total_len * (size_t)max_total_len * sizeof(float));
    ws->ffn_hidden        = (float *)malloc((size_t)max_total_len * (size_t)d_ff * sizeof(float));

    if (!ws->state || !ws->attn_norm_out || !ws->accumulated_state ||
        !ws->qkv_buf || !ws->attn_out || !ws->scores || !ws->ffn_hidden) {
        free_reasoning_workspace(ws);
        return NULL;
    }

    return ws;
}

void free_reasoning_workspace(ReasoningWorkspace *ws) {
    if (!ws) return;
    free(ws->state);
    free(ws->attn_norm_out);
    free(ws->accumulated_state);
    free(ws->qkv_buf);
    free(ws->attn_out);
    free(ws->scores);
    free(ws->ffn_hidden);
    free(ws);
}

//=========== All mathematical functions ============

void matrix_multiply(float *C, const float *A, const float *B, int M, int K, int N) {
    memset(C, 0, (size_t)M * (size_t)N * sizeof(float));
    for (int i = 0; i < M; i++) {
        for (int k = 0; k < K; k++) {
            float a_ik = A[i * K + k];
            for (int j = 0; j < N; j++) {
                C[i * N + j] += a_ik * B[k * N + j];
            }
        }
    }
}

// Cache-tiled matrix multiplication: C[M x N] = A[M x K] * B[K x N]
void matrix_multiply_tiled(
    float * restrict C,
    const float * restrict A,
    const float * restrict B,
    int M, int K, int N
) {
    memset(C, 0, (size_t)M * (size_t)N * sizeof(float));

    #pragma omp parallel for schedule(static) if(M >= 16)
    for (int ii = 0; ii < M; ii += MATMUL_TILE_SIZE) {
        int i_max = (ii + MATMUL_TILE_SIZE < M) ? (ii + MATMUL_TILE_SIZE) : M;
        for (int kk = 0; kk < K; kk += MATMUL_TILE_SIZE) {
            int k_max = (kk + MATMUL_TILE_SIZE < K) ? (kk + MATMUL_TILE_SIZE) : K;
            for (int jj = 0; jj < N; jj += MATMUL_TILE_SIZE) {
                int j_max = (jj + MATMUL_TILE_SIZE < N) ? (jj + MATMUL_TILE_SIZE) : N;
                for (int i = ii; i < i_max; i++) {
                    float * restrict c_row = &C[i * N];
                    for (int k = kk; k < k_max; k++) {
                        float a_ik = A[i * K + k];
                        const float * restrict b_row = &B[k * N];
                        #pragma omp simd
                        for (int j = jj; j < j_max; j++) {
                            c_row[j] += a_ik * b_row[j];
                        }
                    }
                }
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

// Fused residual add + LayerNorm: out = LayerNorm(x + residual) * gamma + beta
void apply_residual_layer_norm(
    float * restrict out,
    const float * restrict x,
    const float * restrict residual,
    const float * restrict gamma,
    const float * restrict beta,
    int rows,
    int d
) {
    #pragma omp parallel for schedule(static) if(rows >= 16)
    for (int i = 0; i < rows; i++) {
        const float * restrict x_row = x + i * d;
        const float * restrict r_row = residual + i * d;
        float * restrict out_row = out + i * d;

        float mean = 0.0f;
        for (int j = 0; j < d; j++) {
            float v = x_row[j] + r_row[j];
            out_row[j] = v;
            mean += v;
        }
        mean /= (float)d;

        float var = 0.0f;
        for (int j = 0; j < d; j++) {
            float diff = out_row[j] - mean;
            var += diff * diff;
        }
        float inv_std = 1.0f / sqrtf(var / (float)d + 1e-5f);

        #pragma omp simd
        for (int j = 0; j < d; j++) {
            out_row[j] = ((out_row[j] - mean) * inv_std) * gamma[j] + beta[j];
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

void apply_softmax_opt(float * restrict x, int rows, int cols) {
    #pragma omp parallel for schedule(static) if(rows >= 16)
    for (int i = 0; i < rows; i++) {
        float * restrict row = x + i * cols;
        float max_val = row[0];
        for (int j = 1; j < cols; j++) {
            if (row[j] > max_val) max_val = row[j];
        }
        float sum = 0.0f;
        for (int j = 0; j < cols; j++) {
            row[j] = expf(row[j] - max_val);
            sum += row[j];
        }
        float inv_sum = 1.0f / sum;
        #pragma omp simd
        for (int j = 0; j < cols; j++) row[j] *= inv_sum;
    }
}

// Computes scores[i, j] = dot(Q_i, K_j) from interleaved qkv_buf ([seq_len x 3d])
// where row i stores [Q_i (0..d) | K_i (d..2d) | V_i (2d..3d)].
void compute_attention_scores_interleaved(
    float * restrict scores,
    const float * restrict qkv_buf,
    int seq_len,
    int d
) {
    int qkv_stride = 3 * d;
    #pragma omp parallel for schedule(static) if(seq_len >= 16)
    for (int i = 0; i < seq_len; i++) {
        const float * restrict q_row = &qkv_buf[i * qkv_stride];
        float * restrict s_row = &scores[i * seq_len];
        for (int j = 0; j < seq_len; j++) {
            const float * restrict k_row = &qkv_buf[j * qkv_stride + d];
            float sum = 0.0f;
            #pragma omp simd reduction(+:sum)
            for (int k = 0; k < d; k++) {
                sum += q_row[k] * k_row[k];
            }
            s_row[j] = sum;
        }
    }
}

// Computes attn_out[i] = sum_j scores[i, j] * V_j from interleaved qkv_buf ([seq_len x 3d]).
void compute_attention_values_interleaved(
    float * restrict attn_out,
    const float * restrict scores,
    const float * restrict qkv_buf,
    int seq_len,
    int d
) {
    int qkv_stride = 3 * d;
    memset(attn_out, 0, (size_t)seq_len * (size_t)d * sizeof(float));
    #pragma omp parallel for schedule(static) if(seq_len >= 16)
    for (int i = 0; i < seq_len; i++) {
        const float * restrict s_row = &scores[i * seq_len];
        float * restrict out_row = &attn_out[i * d];
        for (int j = 0; j < seq_len; j++) {
            float w = s_row[j];
            const float * restrict v_row = &qkv_buf[j * qkv_stride + 2 * d];
            #pragma omp simd
            for (int k = 0; k < d; k++) {
                out_row[k] += w * v_row[k];
            }
        }
    }
}

float silu(float x) {
    return x / (1.0f + expf(-x));
}

float sigmoid_activation(float x) {
    return 1.0f / (1.0f + expf(-x));
}

// Computes C = A * B^T (A: [M x K], B: [N x K], C: [M x N])
void matrix_multiply_transpose_b(float *C, const float *A, const float *B, int M, int K, int N) {
    memset(C, 0, (size_t)M * (size_t)N * sizeof(float));
    for (int i = 0; i < M; i++) {
        for (int j = 0; j < N; j++) {
            float sum = 0.0f;
            for (int k = 0; k < K; k++) {
                sum += A[i * K + k] * B[j * K + k];
            }
            C[i * N + j] = sum;
        }
    }
}

//=========================================

void self_attention_block_optimized(
    float * restrict out,
    const float * restrict x,
    const ReasoningEncoder *model,
    int seq_len,
    float * restrict qkv_buf,   // [seq_len x 3d] (reused as proj_out)
    float * restrict attn_out,  // [seq_len x d]
    float * restrict scores     // [seq_len x seq_len]
) {
    int d = model->model_embedding_dimension;

    matrix_multiply_tiled(qkv_buf, x, model->attention_qkv_weight_matrix, seq_len, d, 3 * d);
    compute_attention_scores_interleaved(scores, qkv_buf, seq_len, d);
    apply_softmax_opt(scores, seq_len, seq_len);
    compute_attention_values_interleaved(attn_out, scores, qkv_buf, seq_len, d);

    // Safe to reuse the first [seq_len x d] slice of qkv_buf for proj_out now
    float *proj_out = qkv_buf;
    matrix_multiply_tiled(proj_out, attn_out, model->attention_output_weight_matrix, seq_len, d, d);
    apply_residual_layer_norm(
        out, proj_out, x,
        model->attention_layer_norm_gamma,
        model->attention_layer_norm_beta,
        seq_len, d
    );
}

void feed_forward_block_optimized(
    float * restrict out,               // [seq_len x d]
    const float * restrict x,           // [seq_len x d]
    const ReasoningEncoder *model,
    int seq_len,
    // Pre-allocated scratch buffers
    float * restrict ffn_hidden,        // [seq_len x d_ff]
    float * restrict ffn_out            // [seq_len x d]
) {
    int d = model->model_embedding_dimension;
    int d_ff = model->feed_forward_hidden_dimension;

    // 1. First linear projection: [seq_len x d] * [d x d_ff] -> [seq_len x d_ff]
    matrix_multiply_tiled(ffn_hidden, x, model->feed_forward_first_layer_weights, seq_len, d, d_ff);

    // 2. Add first layer bias + SiLU activation in one pass
    const float * restrict b1 = model->feed_forward_first_layer_bias;
    #pragma omp parallel for schedule(static) if(seq_len >= 16)
    for (int i = 0; i < seq_len; i++) {
        float *row = &ffn_hidden[i * d_ff];
        for (int j = 0; j < d_ff; j++) {
            row[j] = silu(row[j] + b1[j]);
        }
    }

    // 3. Second linear projection: [seq_len x d_ff] * [d_ff x d] -> [seq_len x d]
    matrix_multiply_tiled(ffn_out, ffn_hidden, model->feed_forward_second_layer_weights, seq_len, d_ff, d);

    // 4. Add second layer bias
    const float * restrict b2 = model->feed_forward_second_layer_bias;
    #pragma omp parallel for schedule(static) if(seq_len >= 16)
    for (int i = 0; i < seq_len; i++) {
        float *row = &ffn_out[i * d];
        #pragma omp simd
        for (int j = 0; j < d; j++) {
            row[j] += b2[j];
        }
    }

    // 5. Fused Residual Connection (ffn_out + x) + LayerNorm
    apply_residual_layer_norm(
        out, ffn_out, x,
        model->feed_forward_layer_norm_gamma,
        model->feed_forward_layer_norm_beta,
        seq_len, d
    );
}

// Returns 0 on success, -1 on invalid arguments or dimension mismatch.
// input_sensors has shape [seq_len x sensor_feature_dimension] (row-major).
int forward_reasoning_encoder(
    const ReasoningEncoder * restrict model,
    ReasoningWorkspace * restrict ws,
    const float * restrict input_sensors,
    int seq_len,
    float * restrict out_logits,        // [output_classification_count]
    float halting_threshold             // e.g., 0.99f (ACT standard: 1.0 - eps)
) {
    if (!model || !ws || !out_logits) return -1;
    if (seq_len < 0 || seq_len > model->max_sequence_length) return -1;
    if (seq_len > 0 && !input_sensors) return -1;

    int sensor_dim = model->sensor_feature_dimension;
    int d = model->model_embedding_dimension;
    int think_len = model->thinking_token_count;
    int total_len = think_len + seq_len;
    int num_classes = model->output_classification_count;

    if (total_len > ws->max_total_len ||
        d != ws->d ||
        model->feed_forward_hidden_dimension != ws->d_ff) {
        return -1;
    }

    float *state             = ws->state;
    float *attn_norm_out     = ws->attn_norm_out;
    float *accumulated_state = ws->accumulated_state;
    float *qkv_buf           = ws->qkv_buf;
    float *attn_out          = ws->attn_out;
    float *scores            = ws->scores;
    float *ffn_hidden        = ws->ffn_hidden;

    // 1. Zero accumulated state and assemble initial sequence: [Thinking Tokens | Projected Sensor Frames + Pos Emb]
    memset(accumulated_state, 0, (size_t)total_len * (size_t)d * sizeof(float));
    memcpy(state, model->thinking_embedding_matrix, (size_t)think_len * (size_t)d * sizeof(float));

    if (seq_len > 0) {
        float *sensor_state = &state[think_len * d];
        matrix_multiply_tiled(
            sensor_state,
            input_sensors,
            model->sensor_input_projection_weights,
            seq_len, sensor_dim, d
        );

        const float * restrict sensor_bias = model->sensor_input_projection_bias;
        #pragma omp parallel for schedule(static) if(seq_len >= 16)
        for (int i = 0; i < seq_len; i++) {
            float * restrict dst = &sensor_state[i * d];
            const float * restrict pos_emb = &model->position_embedding_matrix[i * d];
            #pragma omp simd
            for (int j = 0; j < d; j++) {
                dst[j] += sensor_bias[j] + pos_emb[j];
            }
        }
    }

    // 3. Recurrent Reasoning Loop (Universal Transformer + ACT Halting)
    float cumulative_halting_prob = 0.0f;

    for (int step = 0; step < model->maximum_recurrence_steps; step++) {
        const float * restrict step_emb = &model->recurrence_step_embedding_matrix[step * d];

        // Add recurrence step embedding to every token
        #pragma omp parallel for schedule(static) if(total_len >= 16)
        for (int i = 0; i < total_len; i++) {
            float *row = &state[i * d];
            #pragma omp simd
            for (int j = 0; j < d; j++) {
                row[j] += step_emb[j];
            }
        }

        // Shared Encoder Block: Self-Attention -> Feed-Forward Network
        // (Reuses `attn_out` as the [total_len x d] scratch buffer in FFN)
        self_attention_block_optimized(attn_norm_out, state, model, total_len, qkv_buf, attn_out, scores);
        feed_forward_block_optimized(state, attn_norm_out, model, total_len, ffn_hidden, attn_out);

        // Halting probability computed from token 0 (primary thinking summary token)
        float halt_logit = model->halting_mechanism_bias_scalar[0];
        const float * restrict w_halt = model->halting_mechanism_weight_vector;
        #pragma omp simd reduction(+:halt_logit)
        for (int j = 0; j < d; j++) {
            halt_logit += state[j] * w_halt[j];
        }
        float p_halt = sigmoid_activation(halt_logit);

        // ACT weighted state accumulation
        float weight = p_halt;
        int should_halt = 0;
        if (cumulative_halting_prob + p_halt >= halting_threshold || step == model->maximum_recurrence_steps - 1) {
            weight = 1.0f - cumulative_halting_prob;
            should_halt = 1;
        }
        cumulative_halting_prob += weight;

        int n_elems = total_len * d;
        #pragma omp parallel for simd schedule(static) if(n_elems >= 256)
        for (int i = 0; i < n_elems; i++) {
            accumulated_state[i] += weight * state[i];
        }

        if (should_halt) break;
    }

    // 4. Classification Head (pooled from token 0 of accumulated_state)
    matrix_multiply_tiled(out_logits, accumulated_state, model->classification_head_weights, 1, d, num_classes);
    for (int c = 0; c < num_classes; c++) {
        out_logits[c] += model->classification_head_bias[c];
    }

    return 0;
}
