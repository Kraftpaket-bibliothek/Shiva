<div align="center">

# Shiva.ai

### Deep-Tech Open-Source R&D Lab for Military AI & Robotics

**Shiva.ai** is a deep-tech open-source R&D lab transitioning to focus on **Military AI** and **Autonomous Robotics**—designing, engineering, and shipping deterministic, low-latency, and edge-ready systems for defense, tactical robotics, and mission-critical environments.

Instead of hosting a single monolithic codebase on `main`, each product and research track lives on its own dedicated branch. This `main` branch serves as the lab's index—providing a detailed review of every product built so far and direct links to each branch.

</div>

---

## Products & Branch Directory

| # | Product | Domain | Core Stack | Status | Branch Link |
| :-: | :--- | :--- | :--- | :--- | :--- |
| 1 | **ShivaAI Framework (Shiva 2.0)** | Robotics Control & Autonomous Runtime | Rust, C/C++ ABI, Python | Active (Migrated from `main`) | [`shivaAI-Framework`](https://github.com/Kraftpaket-bibliothek/Shiva/tree/shivaAI-Framework) |
| 2 | **Bhujaha (भुजः)** | Household Robotics (3-DOF Manipulator) | Rust, OpenSCAD, Electronics, Firmware | Active Prototype | [`Bhujaha-(भुजः)`](https://github.com/Kraftpaket-bibliothek/Shiva/tree/Bhujaha-(%E0%A4%AD%E0%A5%81%E0%A4%9C%E0%A4%83)) |
| 3 | **Nandi (SLM)** | Lightweight Multimodal Small Language Model | Python, PyTorch, FastAPI | Active R&D | [`SLM`](https://github.com/Kraftpaket-bibliothek/Shiva/tree/SLM) |
| 4 | **Sankalpa** | Structured Decision Intelligence Engine | Python, Pure NumPy | Research | [`sankalpa`](https://github.com/Kraftpaket-bibliothek/Shiva/tree/sankalpa) |
| 5 | **Yukti (युक्ति)** | Neuro-Symbolic Decision Engine (SMT) | Python, NumPy, spaCy | Proof of Concept | [`Yukti`](https://github.com/Kraftpaket-bibliothek/Shiva/tree/Yukti) |
| 6 | **DoomBot** | Tactical Micro-Robot SLM, CAD & Sim | Pure C, OpenSCAD, MuJoCo | Active R&D | [`DoomBot`](https://github.com/Kraftpaket-bibliothek/Shiva/tree/DoomBot) |

> **Note on branch naming:** The Shiva 2.0 framework branch is named `shivaAI-Framework` because Git does not permit spaces in branch names.

---

## Detailed Product Reviews

### 1. ShivaAI Framework (Shiva 2.0)

- **Branch:** [`shivaAI-Framework`](https://github.com/Kraftpaket-bibliothek/Shiva/tree/shivaAI-Framework)
- **Domain:** Real-time Autonomous Runtime & Cognitive OS for Robotics, Rocketry, Drones, and Physical Actuators
- **Tech Stack:** Rust (`lib`, `cdylib`, `staticlib`), C / C++ headers (`bindings/c`, `bindings/cpp`), Python wrapper (`bindings/python`), CMake

#### Overview
The **ShivaAI Framework** is the lab's flagship control runtime. It is engineered for physical hardware that cannot tolerate unpredictable latency spikes, garbage collection pauses, or unconstrained neural network outputs. Migrated from the original `main` branch, it provides a zero-allocation, sub-millisecond control loop with native C-ABI exports so it can drop directly into Rust, C, C++, Python, ROS/ROS2, and embedded flight stacks.

#### Architecture & Key Capabilities
- **5-Node Mothership Runtime:** Coordinates five specialized nodes (`fast_decision`, `long_vision`, `explorer`, `failure_engine`, and `guardrail`) through a centralized `orchestrator` and shared state layer.
- **RL & Safety Algorithms:** Includes modular Rust implementations of Soft Actor-Critic (`SAC`), Constrained Policy Optimization (`CPO`), Twin Delayed DDPG (`TD3`), Implicit Quantile Networks (`IQN`), and Random Network Distillation (`RND`), wrapped behind clean brain facade traits (`policy`, `constraint`, `risk`, `anomaly`, `skill_vault`).
- **Environment Matrix & Actuator Buffer:** Maintains a fixed-capacity sliding window (`EnvironmentMatrix`) with per-node read access rules, paired with a staged `ActuatorSignal` dispatch interface.
- **Protocol & FFI Layer:** Separates external system telemetry (`SystemInputDTO`) from Shiva outputs (`ShivaOutputDTO`) through a `ManInTheMiddle` orchestrator exposed via C-ABI FFI.
- **Verification:** Includes unit tests, framework integration tests (`tests/framework_tests.rs`), and safety invariant tests (`tests/safety_invariant_tests.rs`) covering action bounds, slew-rate limits, NaN/Inf sanitization, rule-mask enforcement, and emergency fallback. All 39 tests pass with `RUSTFLAGS="-D warnings"`.

#### Strengths & Review
- Strong architectural separation between `framework`, `brain`, `algorithms`, `nodes`, `environment`, `protocol`, and `ffi`.
- Zero-heap hot-path design and multi-language bindings make it genuinely practical to embed in real-time loops.
- **Areas to mature:** Some algorithm structs still hold placeholder/mocked logic rather than full production training loops, and the `benches/latency_bench.rs` benchmark is still partially mocked. Build artifacts (`target/`) are also currently tracked in the branch; removing them will shrink the branch significantly.

---

### 2. Bhujaha (भुजः)

- **Branch:** [`Bhujaha-(भुजः)`](https://github.com/Kraftpaket-bibliothek/Shiva/tree/Bhujaha-(%E0%A4%AD%E0%A5%81%E0%A4%9C%E0%A4%83))
- **Domain:** Open-Source 3-DOF Household Robotic Manipulator
- **Tech Stack:** Rust (`shivaFramework`), OpenSCAD CAD, Electronics schematics, Embedded Firmware

#### Overview
**Bhujaha (भुजः)** applies the Shiva real-time framework to physical hardware: a low-cost, open-source 3-DOF household robotic arm targeting a manufacturing bill of materials under **₹20,000 INR (~$240 USD)**. Its core mission is democratizing domestic robotics with a **"Teach-Once, Replay Forever"** workflow.

#### Architecture & Key Capabilities
- **Kinesthetic Lead-Through Teaching:** Users press a record button, physically guide the compliant arm through a chore (such as wiping a countertop or pick-and-place), and stream 12-bit magnetic encoder angles at 50–100 Hz.
- **Trajectory Smoothing & Safety:** Shiva ingests raw joint angles, smooths tremor and jerk using spline conditioning, and applies CPO safety guardrails (speed clamps, torque limits, and virtual workspace walls) before autonomous replay.
- **Full-Stack Hardware Repo:** Organizes mechanical designs (`openscad/`), electronics (`electronics/`), firmware (`firmware/`), and the control runtime (`shivaFramework/`) under a single branch.

#### Strengths & Review
- Compelling, concrete hardware-software integration story that directly validates why Shiva's safety guardrails and low-latency control loop matter in homes around humans and pets.
- **Areas to mature:** As noted in recent commit messages, the CAD drawings are currently too generic and need a ground-up mechanical redesign before production-ready manufacturing.

---

### 3. Nandi (SLM)

- **Branch:** [`SLM`](https://github.com/Kraftpaket-bibliothek/Shiva/tree/SLM)
- **Domain:** Domain-Specialized Multimodal Small Language Model (~29.8M Parameters)
- **Tech Stack:** Python 3.9+, PyTorch, Hugging Face `tokenizers`, FastAPI

#### Overview
**Nandi** is a lightweight, domain-specialized **Small Language Model (SLM)** designed to bridge human-facing user interfaces with Shiva.ai's control and orchestration systems. It supports both text reasoning and multimodal image-caption alignment while remaining compact enough to train on Apple Silicon (MPS) or modest GPUs.

#### Architecture & Key Capabilities
- **Modern Causal Decoder-Only Transformer (~29.8M params):**
  - 9 transformer layers, `d_model = 512`, 8 query heads / 2 KV heads (**GQA**, `head_dim = 64`), MLP hidden dim `2048`.
  - **RoPE** (Rotary Position Embeddings) with `ModelConfig.max_seq_len = 256` (RoPE cache default capacity `8192`).
  - **PyTorch SDPA** (`F.scaled_dot_product_attention`) leveraging FlashAttention where available.
  - **Pre-LN**, **GELU** activations, **weight tying** between input embeddings and LM head, and **orthogonal initialization**.
- **Custom Byte-Level BPE Tokenizer:** Vocabulary of `9,714` tokens including reasoning delimiter `<|thought|>`.
- **Multi-Stage Training Pipeline:** Pre-training on a ~2.2 MB domain corpus (`data.txt`), Supervised Fine-Tuning (SFT) on 500 curated Q&A reasoning pairs (`nandiTrain.jsonl`), projector alignment warmup (`stage1AlignmentNandi.py`), and end-to-end multimodal fine-tuning (`stage2MultimodalNandi.py`).
- **Continuous Feedback & UI:** Includes an online human feedback logger/trainer and a FastAPI web chat UI (`src/chat.py`).

#### Strengths & Review
- Cleanly refactored architecture (`src/interfaces.py`, `src/config.py`) with well-structured training stages and modern transformer building blocks.
- **Areas to mature:** With ~29.8M parameters and a small curated SFT dataset (500 pairs), Nandi excels as a fast, inspectable research SLM and domain bridge rather than a general-purpose assistant. Scaling dataset quality and adding automated evaluation benchmarks will be the key next steps.

---

### 4. Sankalpa

- **Branch:** [`sankalpa`](https://github.com/Kraftpaket-bibliothek/Shiva/tree/sankalpa)
- **Domain:** Structured Decision Intelligence & Option Ranking Engine (139M Parameters)
- **Tech Stack:** Python 3.12, Pure NumPy (zero deep-learning framework dependency)

#### Overview
**Sankalpa** takes a deliberate departure from generative chatbots: instead of producing freeform text, it accepts a **scenario** and a **list of candidate actions**, and outputs a **ranked probability distribution** with auditable confidence scores for every option. Built with **pure NumPy** and no heavy ML framework runtime, it targets ~139 MB RAM at INT8 precision.

#### Architecture & Key Capabilities
- **Choice-Maker, Not Chatbot:** Eliminates freeform generation and sampling drift for workflows where systems must select from a finite set of known actions.
- **Domain-Agnostic Design:** Documented with a **medical triage & emergency intervention** baseline (dataset and weights are not committed in the branch), while allowing users to train or fine-tune on any domain (DevOps/SRE, finance, robotics, compliance, supply chain) using custom preference pairs.
- **From-Scratch NumPy Implementation:** Includes `src/`, `training/`, `data/`, `model_artifacts/`, `userInteraction/`, and an architecture diagram (`transformerArchitecture.drawio`).

#### Strengths & Review
- Sharp, differentiated problem framing—structured probability ranking is far easier to audit, bound, and integrate into software pipelines than freeform LLM text.
- Pure NumPy implementation provides exceptional transparency and portability.
- **Areas to mature:** Currently at the research stage. Adding rigorous calibration metrics (e.g., Brier score, Expected Calibration Error) and out-of-domain generalization benchmarks will strengthen its suitability for high-stakes deployments.

---

### 5. Yukti (युक्ति)

- **Branch:** [`Yukti`](https://github.com/Kraftpaket-bibliothek/Shiva/tree/Yukti)
- **Domain:** Zero-Hallucination Neuro-Symbolic Decision Adjudication Engine
- **Tech Stack:** Python 3.10+, NumPy, spaCy, Regex

#### Overview
**Yukti (युक्ति)** is a proof-of-concept **neuro-symbolic decision engine** built for regulated, safety-critical domains (finance, aerospace, robotics, healthcare, compliance) where probabilistic AI guesses are unacceptable. It enforces a strict **3-field input contract** (`Rules`, `Facts`, `Target`) and separates natural language perception from deterministic mathematical reasoning.

#### Architecture & Key Capabilities
- **Decoupled Perception + Theorem Proving:** Uses spaCy syntactic dependency parsing and Regex solely to extract variables, operators, and thresholds into a session-scoped **Dynamic Symbol Table**—no hardcoded ontologies required.
- **NumPy-Native $\text{DPLL}(\mathcal{T})$ SMT Solver:** Compiles policy logic into decidable quantifier-free fragments (`QF_LRA` / `QF_LIA`), combining a CDCL/DPLL SAT skeleton with a 2-phase Simplex theory solver implemented in NumPy.
- **Provable Audit Trails & Edge Readiness:** Returns deterministic decisions backed by unsatisfiable cores (the exact conflicting rule/fact pair). Runs without GPUs or cloud APIs, targeting sub-10ms execution even on edge hardware like a Raspberry Pi.

#### Strengths & Review
- Arguably the most mathematically principled component in the lab: eliminating hallucinations by delegating adjudication to an SMT solver rather than a language model.
- Clear documentation spanning executive value, formal theory, and architecture.
- **Areas to mature:** Explicitly marked as a proof of concept—its README notes that the Logic Engine can be simplified further and that the production core engine is intended for a separate repository.

---

### 6. DoomBot

- **Branch:** [`DoomBot`](https://github.com/Kraftpaket-bibliothek/Shiva/tree/DoomBot)
- **Domain:** Tactical Micro-Robot Small Language Model (~10M Parameters), Hardware CAD & MuJoCo Simulation
- **Tech Stack:** Pure C (`model.c`, `model.h`), OpenSCAD (`CAD/`), MuJoCo (`sim/shiva.xml`)

#### Overview
**DoomBot** (formerly `camel`) is an ultra-lightweight **~10M-parameter recurrent reasoning SLM** written directly in **pure C**, paired with parametric 3D CAD and MuJoCo simulation for a **~68 mm rolling spherical micro-robot** suited for reconnaissance and constrained tactical environments.

#### Architecture & Key Capabilities
- **Zero-Allocation Native C Inference (`ReasoningWorkspace`):** Allocates scratch buffers once at startup for zero-`malloc` control loops, with buffer reuse, fused QKV matrix multiplication, pre-scaled $W_q$, operator fusion, $32 \times 32$ cache-tiled matmul, `restrict` + `#pragma omp simd` vectorization, and thresholded OpenMP multithreading.
- **Weight-Pushing & MuJoCo Training Integration:** Includes `sim/shiva.xml` for MuJoCo simulation training and a C API for pushing trained weights into the model.
- **Parametric Spherical Robot Hardware (`CAD/`):** OpenSCAD models (`assembly.scad`, `outer_shell.scad`, `inner_cradle.scad`, `components.scad`) for a passive-gravity-stabilized rolling sphere carrying an ESP32S3, DRV8833 motor driver, 6-axis IMU, and 4× VL53L0X ToF sensors.

#### Strengths & Review
- End-to-end co-design combining bare-metal C inference optimization, mechanical CAD, and physics simulation in one branch.
- **Areas to mature:** Continue expanding training runs in MuJoCo, end-to-end hardware-in-the-loop validation, and target microcontroller benchmarking.

---

## Legacy & Archive Branches

Earlier milestones of the Shiva platform remain preserved on GitHub for reference:

| Branch | Description | Link |
| :--- | :--- | :--- |
| `v2.0_production` | Production merge snapshot prior to the `shivaAI-Framework` migration | [`v2.0_production`](https://github.com/Kraftpaket-bibliothek/Shiva/tree/v2.0_production) |
| `v1.0_production` | Original Python-based Shiva.ai v1.0 on-device cognitive OS (multi-agent cortical swarm, hybrid vector-graph memory, sleep consolidation) | [`v1.0_production`](https://github.com/Kraftpaket-bibliothek/Shiva/tree/v1.0_production) |

---

<div align="center">

**Shiva.ai** — *Open-Source Deep-Tech R&D in Military AI & Robotics*

</div>
