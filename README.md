<div align="center">

# camel

<img width="255" height="185" alt="Screenshot 2026-12-27 at 11 18 38 PM" src="https://github.com/user-attachments/assets/759fda52-6fc4-4a94-9a34-e02808ef4e4c" />

<br />

![Written in C](https://img.shields.io/badge/Written%20in-C-00599C?style=for-the-badge&logo=c&logoColor=white)
![Flagship Physical AI Model](https://img.shields.io/badge/Flagship-Physical%20AI%20Model-FF6B35?style=for-the-badge)

A ~10M-parameter recurrent reasoning model written in pure C for a micro round robot shaped as a ball.

</div>

## Optimizations

All of these optimizations aim at the same goal: **move less data through RAM, reuse memory, and keep the CPU busy.** Below is what `model.c` actually does, with concrete examples.

---

### 1. Allocate Memory Once (`ReasoningWorkspace`)

**Problem:** Calling `malloc()` and `free()` inside every inference call is slow and fragments memory — bad for a robot running a control loop dozens of times a second.

**What we do:** `create_reasoning_workspace()` allocates all 7 scratch buffers once at startup and passes them into `forward_reasoning_encoder()`. During inference, there are **zero** heap allocations.

```c
// Once at startup
ReasoningWorkspace *ws = create_reasoning_workspace(model);

// Every tick of the robot's loop (zero malloc/free)
forward_reasoning_encoder(model, ws, tokens, seq_len, logits, 0.99f);
```

---

### 2. Reuse Buffers Instead of Creating New Ones

**Problem:** Separate buffers for every intermediate tensor make the working set larger, which pushes data out of the CPU's fast L1/L2 cache into slower RAM.

**What we do:** Once a buffer's old data is no longer needed, we overwrite it with the next step's output:
- In self-attention, after `scores * V` finishes, we never read `Q`, `K`, or `V` again. So the output projection (`proj_out`) writes straight into the start of `qkv_buf`.
- In `forward_reasoning_encoder()`, `attn_out` is handed to the FFN block and reused as `ffn_out`.

**Example:** Suppose `total_len = 20` and `d = 64`. One `[20 × 64]` float buffer is `20 × 64 × 4 = 5,120 bytes` (~5 KB). Reusing `qkv_buf` and `attn_out` saves **2 extra buffers (~10 KB)** per forward pass, keeping more data inside L1 cache (typically 32–48 KB per core).

---

### 3. Fuse Q, K, and V Into One Matrix Multiply

**Before:** Three separate calls on the exact same input `x`:
```c
Q = x * W_q;  // [S × d] × [d × d]
K = x * W_k;  // [S × d] × [d × d]
V = x * W_v;  // [S × d] × [d × d]
```
The CPU has to read `x` from memory **3 times**.

**After:** We pack `[W_q | W_k | W_v]` side-by-side into one `[d × 3d]` matrix (`attention_qkv_weight_matrix`) and run a single matmul:
```c
qkv_buf = x * W_qkv;  // [S × d] × [d × 3d]
```
For every token row `i`, `Q`, `K`, and `V` sit right next to each other in memory:
```text
row i: [ Q_i (0..d) | K_i (d..2d) | V_i (2d..3d) ]
```
The CPU reads `x` **once** instead of 3 times, and the wider `3d` output gives SIMD lanes and CPU cores more parallel work per call.

---

### 4. Pre-Scale `W_q` Once at Startup

Normally, attention divides every score by $\sqrt{d}$:

$$\frac{(X W_Q)(X W_K)^T}{\sqrt{d}}$$

That means looping over all `S × S` scores on every single inference just to multiply by `1 / sqrt(d)`.

Because multiplication is associative, that's mathematically identical to:

$$\left(X \cdot \frac{W_Q}{\sqrt{d}}\right)(X W_K)^T$$

**Example:** For `d = 64`, we multiply every element in the `W_q` columns of `attention_qkv_weight_matrix` by `1 / 8.0f = 0.125f` once when the model is created/loaded. During inference, scaling is **completely free** — zero extra instructions.

---

### 5. Combine Loops to Cut Memory Passes (Operator Fusion)

Reading and writing RAM is often slower than doing the math itself. Whenever two small operations touch the same array back-to-back, we merge them into one loop:

- **Residual + LayerNorm (`apply_residual_layer_norm`):**
  - *Before:* loop 1 writes `out = x + residual` to RAM; loop 2 immediately reads `out` back to compute mean and variance.
  - *After:* compute `v = x[j] + residual[j]` and add it to `mean` in the same loop.
  - *Savings:* With `S = 20, d = 64`, you avoid writing and re-reading ~10 KB on every attention block and every FFN block.
- **FFN bias + SiLU:**
  - *Before:* one loop adds `b1[j]` to `ffn_hidden`; a second loop applies `silu(...)`.
  - *After:* `row[j] = silu(row[j] + b1[j])` in one pass.
- **Reciprocal multiply in Softmax (`apply_softmax_opt`):**
  - *Before:* `row[j] /= sum` (division is slow on most CPUs).
  - *After:* compute `inv_sum = 1.0f / sum` once per row, then do `row[j] *= inv_sum` (multiplication is fast and vectorizes cleanly).

---

### 6. Cache-Tiled Matrix Multiplication (`matrix_multiply_tiled`)

Most of the runtime is spent in matrix multiplication. A naive loop scans across huge rows and keeps evicting data from the CPU's small L1 cache.

**What we do:** We chop `M`, `K`, and `N` into `32 × 32` blocks (`MATMUL_TILE_SIZE = 32`).
- One `32 × 32` tile of `float` is `32 × 32 × 4 = 4 KB`.
- Three active tiles (`A`, `B`, `C`) take only **12 KB total**, so they fit comfortably inside a typical 32–48 KB L1 cache without kicking each other out.
- Inside each tile, we loop in `i → k → j` order so `b_row[j]` and `c_row[j]` are read and written sequentially (one cache line at a time, instead of jumping down columns).

---

### 7. Help the Compiler Vectorize (`restrict` + `#pragma omp simd`)

By default, C compilers have to be cautious: if two pointers *might* overlap in memory, the compiler cannot process 4 or 8 floats at once using SIMD instructions (NEON on ARM, AVX2 on x86).

**What we do:** Mark pointers with `restrict` to promise they don't overlap:
```c
void matrix_multiply_tiled(
    float * restrict C,
    const float * restrict A,
    const float * restrict B,
    int M, int K, int N
)
```
Paired with `#pragma omp simd` on inner loops (and `reduction(+:sum)` for dot products and the halting logit), the compiler can safely pack multiple floats into a single vector register.

---

### 8. Multithreading With Size Thresholds (OpenMP)

Splitting a loop across CPU cores helps on large tensors, **but** waking up worker threads costs time. On tiny tensors, that overhead is slower than running on one core.

**What we do:** Guard every `#pragma omp parallel for` with a minimum size check:
- Matrix multiply, LayerNorm, softmax, attention, FFN: only go parallel when rows/sequence length `>= 16`.
- State accumulation: only go parallel when `total_len * d >= 256`.

**Example:** The final classification head multiplies `[1 × d] × [d × num_classes]`. Because `M = 1 < 16`, it runs immediately on the current thread instead of wasting time syncing other cores.

---

## Robot Structure

The physical robot is a **tennis-ball-sized (~68 mm) rolling sphere** designed so only the outer shell rotates while the internal electronics remain horizontal via passive gravity stabilization. Parametric 3D CAD models live in [`CAD/`](./CAD/README.md) (open [`CAD/assembly.scad`](./CAD/assembly.scad) in OpenSCAD for a labeled cutaway view).

* **Outer Shell (`68 mm OD / 63 mm ID`):** Two-half clear polycarbonate/PETG sphere with a tongue-and-groove seam, allowing internal optical sensors to see surroundings in any rolling direction.
* **Drive & Passive Stabilization:** An internal 2-wheel differential cart (`2× N20` micro gearmotors with `22 mm` wheels) drives against the bottom inner wall while a top spring-loaded `6 mm` caster ball maintains traction against the upper inner wall. A `1S 500 mAh` LiPo battery sits at the very bottom as a low-CG counterweight to keep the inner cradle horizontal.
* **Horizontal Electronics Deck:**
  * **Compute:** `Seeed Studio XIAO ESP32S3` (Wi-Fi/BLE, 8 MB PSRAM, built-in LiPo charger)
  * **Motor Driver:** `DRV8833` dual H-bridge
  * **Motion & Stability:** 6-axis IMU (`MPU6050` / `ICM-42688`) for tilt, rolling feedback, and collision detection
  * **Surrounding Awareness:** `4× VL53L0X` ToF laser distance sensors mounted at `0° / 90° / 180° / 270°` around the deck perimeter
