//! Shiva 2.0 — Performance Regression Benchmarks
//!
//! Measures:
//! - Single cycle latency (p50, p95, p99 over 10,000 cycles)
//! - EnvironmentMatrix push/read throughput
//! - Full pipeline throughput
//!
//! Run with: cargo bench --bench latency_bench

use shiva::config::ShivaBuilder;
use shiva::environment::EnvironmentMatrix;
use shiva::protocol::systemSide::SystemInputDTO;
use std::hint::black_box;
use std::time::Instant;

fn main() {
    println!("Running Shiva latency benchmark...");

    let cycles = 10_000usize;
    let mut latencies = Vec::with_capacity(cycles);
    let mut runtime = ShivaBuilder::new().build().expect("Failed to build ShivaRuntime");
    let mut input = SystemInputDTO::default();

    // Warmup
    for step in 0..1_000u64 {
        input.timestep = step;
        let _ = black_box(runtime.step(input).expect("Warmup step failed"));
    }

    // Benchmark
    for step in 0..cycles {
        input.timestep = step as u64;
        input.state[0] = (step as f32 * 0.01).sin();
        let start = Instant::now();
        let out = runtime.step(black_box(input)).expect("Benchmark step failed");
        black_box(out);
        latencies.push(start.elapsed());
    }

    latencies.sort();

    let p50 = latencies[cycles / 2];
    let p95 = latencies[(cycles as f64 * 0.95) as usize];
    let p99 = latencies[(cycles as f64 * 0.99) as usize];

    println!("Results over {} cycles:", cycles);
    println!("  p50: {:?}", p50);
    println!("  p95: {:?}", p95);
    println!("  p99: {:?}", p99);

    // EnvironmentMatrix benchmark
    println!("Running EnvironmentMatrix throughput benchmark...");
    let mut matrix = EnvironmentMatrix::__init__();
    let action = [0.1f32; 32];
    let mask = [0u8; 32];
    let start = Instant::now();
    for i in 0..cycles {
        matrix.pushRowToMatrix(black_box(action), i as f32, mask);
    }
    let elapsed = start.elapsed();
    black_box(&matrix);
    println!("{} matrix pushes completed in {:?}", cycles, elapsed);
}
