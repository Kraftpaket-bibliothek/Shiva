// Algorithms Layer Module Declarations
//
// WHAT: Registers all RL algorithm implementations in the crate's module tree.
// WHY: Required by Rust's module system so `src/brain/` facades can import algorithm types.

#[allow(non_snake_case)]
pub mod softActorCriticNetwork;
pub mod cpo;
#[allow(non_snake_case)]
pub mod implicitQuantileNetworks;
pub mod td3;
pub mod rnd;
