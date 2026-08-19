// RUN: %xiasimcc %s -o %t
// RUN: env XIA_SIM_TRACE=1 %t 2>&1 | %FileCheck %s

#include <cuda_runtime.h>

#include <cstdio>
#include <cstdlib>

#define CUDA_CHECK(expression)                                                 \
  do {                                                                         \
    const cudaError_t error = (expression);                                    \
    if (error != cudaSuccess) {                                                \
      std::fprintf(stderr, "CUDA error: %s\n", cudaGetErrorString(error));     \
      return EXIT_FAILURE;                                                     \
    }                                                                          \
  } while (false)

__device__ void print_work_item(int value) {
  printf("KERNEL_PRINTF block=%u thread=%u value=%d\n", blockIdx.x, threadIdx.x,
         value);
}

__global__ void printf_kernel(int base) {
  const unsigned int index = blockIdx.x * blockDim.x + threadIdx.x;
  print_work_item(base + static_cast<int>(index));
}

int main() {
  printf_kernel<<<2, 2>>>(100);
  CUDA_CHECK(cudaGetLastError());
  CUDA_CHECK(cudaDeviceSynchronize());

  std::puts("PRINTF TEST PASSED");
  return EXIT_SUCCESS;
}

// CHECK:      [xia-sim] engine=host-reference-v1 kernel=printf_kernel
// CHECK-SAME: grid=(2,1,1) block=(2,1,1) work_items=4
// CHECK-NEXT: KERNEL_PRINTF block=0 thread=0 value=100
// CHECK-NEXT: KERNEL_PRINTF block=0 thread=1 value=101
// CHECK-NEXT: KERNEL_PRINTF block=1 thread=0 value=102
// CHECK-NEXT: KERNEL_PRINTF block=1 thread=1 value=103
// CHECK-NEXT: PRINTF TEST PASSED
