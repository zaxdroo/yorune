//! Moves the client to another version of Minecraft.
//!
//! `make` runs once, on the version the client was built for. It writes a clue file: fingerprints of game functions
//! and where in them each address, field offset or virtual function number can be read. `find` matches those
//! fingerprints in another version of the game, and `build` fills the values it read into the client.
pub mod build;
pub mod find;
pub mod image;
pub mod known;
pub mod make;
pub mod port;
pub mod token;
