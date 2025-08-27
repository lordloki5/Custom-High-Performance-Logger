# Custom-High-Performance-Logger
Day 1: Custom High-Performance Logger. Create a logger that can be used throughout your projects. 
Key Challenge: Avoid standard I/O (std::cout) in the critical path. 
Log messages should be written to an in-memory queue (a ring buffer is ideal) and flushed to disk by a separate, low-priority thread.

