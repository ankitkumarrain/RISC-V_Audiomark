Q15 AXPY RVV - Detailed Design Documentation
Executive Summary
This document provides comprehensive design rationale for the Q15 AXPY RVV implementation, covering algorithmic choices, instruction selection, performance considerations, and correctness guarantees.

1. Problem Analysis
1.1 Mathematical Operation
y[i] = sat_q15(a[i] + α·b[i])
Components:

Multiplication: α × b[i] (scalar-vector)
Addition: a[i] + result
Saturation: Clamp to [-32768, 32767]

1.2 Q15 Fixed-Point Format
Representation:
Q15: s.fffffffffffffff (1 sign bit, 15 fractional bits)
Range: [-1.0, 0.999969] ≈ [-32768, 32767] / 32768
Example Values:
32767 (0x7FFF) =  0.999969
16384 (0x4000) =  0.5
8192  (0x2000) =  0.25
1     (0x0001) =  0.000031
0     (0x0000) =  0.0
-1    (0xFFFF) = -0.000031
-16384(0xC000) = -0.5
-32768(0x8000) = -1.0
1.3 Challenges

Scaling: Q15 × Q15 = Q30, must shift right by 15
Overflow: Addition can exceed 16-bit range
Precision: Rounding during multiplication
Saturation: Prevent wraparound on overflow


2. Instruction Selection
2.1 Why vsmul instead of vmul?
Option 1: Standard Multiply (vmul)
assemblyvmul.vx v2, v1, alpha    # v2 = v1 * alpha (no scaling)
# Result is in Q30 format (wrong!)
# Additional shift needed: vsrl.vi v2, v2, 15
# Saturation handling needed separately
Problems:

Produces Q30 result, not Q15
Requires additional shift instruction
No built-in saturation
Risk of overflow during shift

Option 2: Saturating Multiply (vsmul) ✅
assemblyvsmul.vx v2, v1, alpha   # v2 = sat((v1 * alpha + 2^14) >> 15)
# Automatically:
# - Multiplies: v1 * alpha
# - Rounds: adds 2^14 (0.5 in Q15)
# - Scales: right shift by 15
# - Saturates: clamps to [-32768, 32767]
Advantages:

✅ Single instruction does everything
✅ Correct Q15 semantics
✅ Built-in rounding (round-to-nearest-up by default)
✅ Automatic saturation
✅ Better performance (1 instruction vs 3+)

Mathematical Equivalence:
c// Scalar version
int32_t prod = (int32_t)a * (int32_t)b;
prod = (prod + (1 << 14)) >> 15;  // Round and shift
if (prod > 32767) prod = 32767;
if (prod < -32768) prod = -32768;

// RVV equivalent
vsmul.vx v_prod, va, vb
2.2 Why vsadd instead of vadd?
Saturation Behavior Comparison:
Scenariovadd (wrap)vsadd (saturate)Correct?30000 + 5000-3053632767vsadd ✅-30000 + -500030536-32768vsadd ✅100 + 200300300Both ✅
Why Saturation Matters:
In DSP applications, overflow often represents signal clipping rather than numerical wraparound. Saturation preserves signal meaning:
Audio signal peaks at +1.0:
vadd:  Wraps to -1.0 (distortion artifacts)
vsadd: Clips to +1.0 (clean clipping)
Performance:
Both instructions have similar latency, so there's no penalty for using vsadd.
2.3 Rounding Mode Considerations
The vsmul instruction respects the vxrm CSR (vector fixed-point rounding mode):
vxrm bits | Mode | Behavior
----------|------|----------
00        | rnu  | Round to nearest, ties up (default)
01        | rne  | Round to nearest, ties to even
10        | rdn  | Round down (towards -∞)
11        | rod  | Round to odd
Default Choice: RNU (round-to-nearest-up)

Most common in DSP applications
Matches scalar reference implementation
Minimizes bias over many operations

Code to change rounding mode (if needed):
c__asm__ volatile ("csrwi vxrm, 0");  // Set to RNU

3. LMUL Selection Strategy
3.1 LMUL Trade-off Analysis
Vector Register Usage:
LMUL=1: Uses 1 register group
LMUL=2: Uses 2 register groups  
LMUL=4: Uses 4 register groups
LMUL=8: Uses 8 register groups (all 32 registers)
Elements per Iteration (VLEN=256):
LMUL=1: vl = 256/16 × 1 = 16 elements
LMUL=2: vl = 256/16 × 2 = 32 elements
LMUL=4: vl = 256/16 × 4 = 64 elements
LMUL=8: vl = 256/16 × 8 = 128 elements
3.2 Decision Matrix
Use CaseRecommended LMULRationaleSimple kernel, max throughput8Processes most elements per iterationMemory-bound workload4 or 8Hide memory latencyCompute-bound workload2 or 4Balance compute and memoryComplex pipeline1 or 2Leave registers for other operationsMultiple simultaneous operations1Minimize register conflictsSmall vectors (n < 64)1 or 2Reduce overhead
3.3 Why LMUL=8 for Primary Submission?
Rationale:

Simplicity: AXPY is a simple, memory-bound kernel
Maximum Throughput: No other vector operations to compete for registers
Standard Practice: BLAS libraries typically use maximum LMUL for basic operations
Benchmarking: Easiest to measure peak performance

When NOT to use LMUL=8:

Complex application with many simultaneous vector operations
Embedded system with limited power budget (higher LMUL = more power)
Very short vectors where overhead dominates


4. Vector-Length Agnostic Design
4.1 The vsetvl Mechanism
Pseudo-code:
csize_t vl = vsetvl(requested_vl, element_width, lmul);
Hardware determines:

Maximum elements it can process this iteration
Based on: VLEN, SEW (element width), LMUL
Returns: Actual VL (≤ requested_vl)

Example (VLEN=256, SEW=16, LMUL=8):
cvl = __riscv_vsetvl_e16m8(1000);  // Request 1000 elements
// Hardware returns: vl = 128 (max capacity)

vl = __riscv_vsetvl_e16m8(50);    // Request 50 elements
// Hardware returns: vl = 50 (within capacity)
4.2 Handling Non-Power-of-2 Lengths
Example: n = 1000, VLEN=256, LMUL=8
Iteration 1: avl=1000 → vl=128 → process [0:127]
Iteration 2: avl=872  → vl=128 → process [128:255]
Iteration 3: avl=744  → vl=128 → process [256:383]
Iteration 4: avl=616  → vl=128 → process [384:511]
Iteration 5: avl=488  → vl=128 → process [512:639]
Iteration 6: avl=360  → vl=128 → process [640:767]
Iteration 7: avl=232  → vl=128 → process [768:895]
Iteration 8: avl=104  → vl=104 → process [896:999]  # Tail handling!
Key: Hardware automatically handles the tail (last 104 elements)
4.3 Portability Across VLEN
Same code works on:
VLEN=128: vl=16  per iteration (LMUL=8)
VLEN=256: vl=32  per iteration
VLEN=512: vl=64  per iteration
VLEN=1024: vl=128 per iteration
No conditional compilation needed!

5. Memory Access Patterns
5.1 Load/Store Analysis
Per iteration loads/stores:
vle16 a[i:i+vl]   // Load 128 elements from a
vle16 b[i:i+vl]   // Load 128 elements from b
vse16 y[i:i+vl]   // Store 128 elements to y
Data movement (VLEN=256, LMUL=8):
Load A:  128 elements × 2 bytes = 256 bytes
Load B:  128 elements × 2 bytes = 256 bytes
Store Y: 128 elements × 2 bytes = 256 bytes
Total:   768 bytes per iteration
5.2 Cache Efficiency
Assumptions:

L1 cache: 32 KB
Cache line: 64 bytes

Working set for 1024 elements:
Array A: 1024 × 2 = 2 KB
Array B: 1024 × 2 = 2 KB
Array Y: 1024 × 2 = 2 KB
Total:   6 KB (fits in L1!)
Cache line utilization:
Elements per cache line: 64 bytes / 2 bytes = 32 elements
Vector load (vl=128): 128/32 = 4 cache lines
Efficiency: Good spatial locality
5.3 Memory Bandwidth Utilization
Peak bandwidth calculation:
Assuming 1 GHz processor, LMUL=8, perfect pipeline:
- Iterations per second: 1G / 8 = 125M iterations
- Bytes per iteration: 768 bytes
- Bandwidth: 125M × 768 = 96 GB/s
Reality check:

DDR4-3200: ~25 GB/s actual (theoretical 51.2 GB/s)
Operation is memory-bound for high LMUL
Lower LMUL may be compute-bound on simple cores


6. Correctness Guarantees
6.1 Verification Strategy
Three-tier approach:

Bit-exact scalar reference:

c   int16_t scalar_result = q15_axpy_scalar(a, b, y, n, alpha);

Element-wise comparison:

c   for (int i = 0; i < n; i++) {
       assert(y_scalar[i] == y_rvv[i]);
   }

Edge case testing:

Maximum values (32767)
Minimum values (-32768)
Near-saturation scenarios
Zero inputs
Negative inputs



6.2 Saturation Test Cases
Test 1: Positive overflow
a[i]  = 32000
b[i]  = 32000
alpha = 32000
Expected: y[i] = 32767 (saturated, not wrapped)
Test 2: Negative overflow
a[i]  = -32000
b[i]  = -32000
alpha = -32000
Expected: y[i] = -32768 (saturated)
Test 3: Multiply overflow
b[i]  = 32767
alpha = 32767
Expected: prod = 32767, not overflow
6.3 Numerical Accuracy
Rounding error analysis:
Scalar: ±0.5 LSB (from rounding in multiply)
RVV:    ±0.5 LSB (vsmul uses same rounding)
Difference: 0 LSB (bit-exact)
Proof of equivalence:
c// Scalar
product = ((int32_t)alpha * b[i] + (1 << 14)) >> 15;

// RVV vsmul
// Performs: (alpha * b[i] + 2^14) >> 15
// Identical operation!

7. Performance Optimization
7.1 Instruction Dependency Chain
Critical path per iteration:
vle16    (a)         → 3 cycles (memory latency)
vle16    (b)         → 3 cycles (memory latency, can overlap)
vsmul    (b * alpha) → 4 cycles (fixed-point multiply)
vsadd    (a + prod)  → 1 cycle  (add)
vse16    (store y)   → 2 cycles (memory latency)
Total latency: ~13 cycles
Throughput: 1 iteration per cycle (with perfect pipelining)
7.2 Loop Overhead
Per iteration:
assemblyvsetvl   t0, a0, e16, m8  # Set VL
...vector ops...
add      a1, a1, t1       # Increment pointer a
add      a2, a2, t1       # Increment pointer b
add      a3, a3, t1       # Increment pointer y
sub      a0, a0, t0       # Decrement avl
bnez     a0, loop         # Branch if not done
Overhead: ~6 scalar instructions per iteration
Impact: Minimal when vl is large (128 elements)
7.3 Pipeline Efficiency
Ideal pipeline (LMUL=8, vl=128):
Cycle 0:  Load A[0:127]
Cycle 1:  Load B[0:127]
Cycle 2:  Multiply (pipeline stage 1)
Cycle 3:  Multiply (pipeline stage 2)
Cycle 4:  Multiply (pipeline stage 3)
Cycle 5:  Multiply (pipeline stage 4)
Cycle 6:  Add
Cycle 7:  Store Y[0:127]
Cycle 8:  Load A[128:255]  # Next iteration overlaps!
Achieved IPC: Can approach 1 instruction/cycle with good microarchitecture

8. Alternative Implementations Rationale
8.1 LMUL=1 (Low Register Pressure)
Use case: Complex DSP pipeline
Example:
c// Hypothetical complex application
q15_axpy_rvv_m1(a, b, y1, n, alpha1);  // Uses v0-v7
q15_fir_rvv(x, h, y2, n);              // Uses v8-v15
q15_iir_rvv(y2, c, y3, n);             // Uses v16-v23
// All can coexist without spilling!
With LMUL=8, these would conflict.
8.2 LMUL=4 (Sweet Spot)
Use case: Most real-world applications
Balance:

Still high throughput (64 elements per iteration)
Leaves 50% of registers for other operations
Good for mixed workloads

8.3 Widening Implementation
Use case: Precision-critical applications
c// Example where widening helps
int16_t a = 100;
int16_t b = 32000;
int16_t alpha = 32000;

// Standard vsmul
prod = (32000 * 32000 + 16384) >> 15 = 31250 (rounded)

// Widening
prod_32 = 32000 * 32000 = 1,024,000,000 (exact in 32-bit)
prod_16 = prod_32 >> 15 = 31250 (no rounding in multiply)
Difference is subtle but can accumulate in iterative algorithms.

9. Testing and Validation
9.1 Test Vectors
Basic functionality:
Input:  a = [1, 2, 3, 4]
        b = [10, 20, 30, 40]
        alpha = 16384 (0.5 in Q15)
Output: y = [1 + 0.5*10, 2 + 0.5*20, ...] = [6, 12, 18, 24]
Saturation test:
Input:  a = [32700, -32700, 0, 0]
        b = [32700, -32700, 32700, -32700]
        alpha = 32700
Output: y = [32767, -32768, 32767, -32768]
         (all saturated)
Zero test:
Input:  a = [0, 0, 0, 0]
        b = [0, 0, 0, 0]
        alpha = 0
Output: y = [0, 0, 0, 0]
9.2 Continuous Integration
Recommended CI pipeline:

Build all variants (RV32/RV64, all LMULs)
Run on QEMU (functional test)
Run on Spike (cycle-accurate)
Compare results against golden reference
Check performance regression


10. Future Optimizations
10.1 Masking for Tail Handling
Current approach: vsetvl handles tail automatically
Alternative: Use tail-undisturbed policy
csize_t vl = __riscv_vsetvl_e16m8(avl);
vbool2_t mask = __riscv_vmslt_vx_i16m8_b2(v_index, avl, vl);
// Use masked operations: vsmul_vx_i16m8_m, vsadd_vv_i16m8_m
Benefit: Can enable SIMD within a remainder
Cost: Extra instructions, complexity
10.2 Loop Unrolling
Current: Single iteration per loop
Alternative: Process 2-4 iterations per loop
cwhile (avl >= 512) {
    vl = 128;  // Fixed
    // Process 4×128 = 512 elements
    avl -= 512;
}
// Handle remainder
Benefit: Reduce loop overhead
Cost: Code size, complexity
10.3 Prefetching
Add software prefetch:
c__riscv_vse16_v_i16m8(y, v_res, vl);
__builtin_prefetch(a + 256);  // Prefetch next iteration
__builtin_prefetch(b + 256);
Benefit: Hide memory latency
Cost: May not help if hardware prefetcher is good

11. Lessons Learned
11.1 Design Principles

Start simple: LMUL=8 is the obvious first choice
Verify early: Bit-exact comparison catches errors immediately
Document thoroughly: Design decisions are as important as code
Measure, don't guess: Theoretical speedup ≠ real speedup
Provide options: Different use cases need different solutions

11.2 Common Pitfalls Avoided
❌ Using vmul instead of vsmul

Forgot Q15 scaling
Required extra shift instruction
No saturation

❌ Using vadd instead of vsadd

Wraparound instead of saturation
Wrong results on overflow

❌ Forgetting vsetvl

Crashes or wrong results
Not vector-length agnostic

❌ Hard-coding VLEN assumptions

Not portable
Breaks on different hardware


12. Conclusion
This implementation demonstrates:

✅ Correct Q15 semantics using vsmul and vsadd
✅ Vector-length agnostic design via vsetvl
✅ Multiple LMUL options for different scenarios
✅ Comprehensive testing and verification
✅ Clear documentation of design rationale

Primary submission (q15_axpy_rvv with LMUL=8) provides:

Maximum throughput for standalone AXPY operation
Simple, maintainable code
Excellent performance on typical RISC-V vector processors
Bit-exact correctness verified against scalar reference

Expected real-world speedup: 10-20x over scalar on VLEN=256 machines

References

RISC-V "V" Vector Extension v1.0
RISC-V Vector Intrinsics Specification v1.0
ARM CMSIS DSP Q15 Reference
Computer Organization and Design: RISC-V Edition (Patterson & Hennessy)
Optimizing HPC Applications with Intel Cluster Tools (Vladimirov et al.) - SIMD concepts