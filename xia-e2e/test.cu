// RUN: %xiasimcc %s -o %t
// RUN: env XIA_SIM_TRACE=1 %t 2>&1 | %FileCheck %s

// This is a heterogeneous source: main executes on the host while axpy_kernel
// is submitted through the CUDA-style XIA runtime boundary. The current xrt
// implementation executes kernels with host-reference-v1; the trace check
// prevents this test from being mistaken for XIA ISA execution.

#include <cuda_runtime.h>

#include <cstdio>
#include <cstdlib>
#include <vector>

#define CUDA_CHECK(expression)                                                 \
  do {                                                                         \
    cudaError_t error = (expression);                                           \
    if (error != cudaSuccess) {                                                 \
      std::fprintf(stderr,                                                      \
                   "CUDA runtime failure at %s:%d: %s (%s)\n"                 \
                   "Check the sibling xrt project for runtime errors.\n",     \
                   __FILE__, __LINE__, cudaGetErrorName(error),                 \
                   cudaGetErrorString(error));                                  \
      return EXIT_FAILURE;                                                      \
    }                                                                           \
  } while (false)

__global__ void axpy_kernel(const int *input, int *output, int scale, int bias,
                            int count) {
  int index = static_cast<int>(blockIdx.x * blockDim.x + threadIdx.x);
  if (index < count)
    output[index] = input[index] * scale + bias;
}

int main() {
  constexpr int count = 257;
  constexpr int scale = 3;
  constexpr int bias = 7;
  constexpr int block_size = 64;
  constexpr int grid_size = (count + block_size - 1) / block_size;
  const std::size_t bytes = static_cast<std::size_t>(count) * sizeof(int);

  std::vector<int> host_input(count);
  std::vector<int> host_output(count, 0);
  for (int index = 0; index < count; ++index)
    host_input[index] = index - 128;

  int *device_input = nullptr;
  int *device_output = nullptr;
  CUDA_CHECK(cudaMalloc(reinterpret_cast<void **>(&device_input), bytes));
  CUDA_CHECK(cudaMalloc(reinterpret_cast<void **>(&device_output), bytes));
  CUDA_CHECK(cudaMemcpy(device_input, host_input.data(), bytes,
                        cudaMemcpyHostToDevice));
  CUDA_CHECK(cudaMemset(device_output, 0, bytes));

  axpy_kernel<<<grid_size, block_size>>>(device_input, device_output, scale,
                                         bias, count);
  CUDA_CHECK(cudaGetLastError());
  CUDA_CHECK(cudaDeviceSynchronize());
  CUDA_CHECK(cudaMemcpy(host_output.data(), device_output, bytes,
                        cudaMemcpyDeviceToHost));

  bool passed = true;
  for (int index = 0; index < count; ++index) {
    const int expected = host_input[index] * scale + bias;
    if (host_output[index] != expected) {
      std::fprintf(stderr, "Mismatch at %d: got %d, expected %d\n", index,
                   host_output[index], expected);
      passed = false;
      break;
    }
  }

  CUDA_CHECK(cudaFree(device_input));
  CUDA_CHECK(cudaFree(device_output));

  if (!passed)
    return EXIT_FAILURE;

  std::printf("TEST PASSED: host/device axpy (%d elements)\n", count);
  return EXIT_SUCCESS;
}

// CHECK: [xia-sim] engine=host-reference-v1 kernel=axpy_kernel
// CHECK-SAME: grid=(5,1,1) block=(64,1,1) work_items=320
// CHECK: TEST PASSED: host/device axpy (257 elements)

