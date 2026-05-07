! RUN: %flang_fc1 -emit-hlfir -fopenmp %s -o - | FileCheck %s

! Test declare reduction without initializer clause for intrinsic types.
! Without an initializer, the private variable should be zero-initialized
! (ADD identity value).

! CHECK-DAG: omp.declare_reduction @add_reduction_z32 : complex<f32> init {
! CHECK:       %[[ZERO1:.*]] = arith.constant 0.000000e+00 : f32
! CHECK:       %[[ZERO2:.*]] = arith.constant 0.000000e+00 : f32
! CHECK:       %[[UNDEF:.*]] = fir.undefined complex<f32>
! CHECK:       %[[INS1:.*]] = fir.insert_value %[[UNDEF]], %[[ZERO1]], [0 : index]
! CHECK:       %[[INS2:.*]] = fir.insert_value %[[INS1]], %[[ZERO2]], [1 : index]
! CHECK:       omp.yield(%[[INS2]] : complex<f32>)
! CHECK:     } combiner {
! CHECK:       fir.addc
! CHECK:     }

! CHECK-DAG: omp.declare_reduction @add_reduction_f32 : f32 init {
! CHECK:       %[[FZERO:.*]] = arith.constant 0.000000e+00 : f32
! CHECK:       omp.yield(%[[FZERO]] : f32)
! CHECK:     } combiner {
! CHECK:       arith.addf
! CHECK:     }

! CHECK-DAG: omp.declare_reduction @add_reduction_i32 : i32 init {
! CHECK:       %[[IZERO:.*]] = arith.constant 0 : i32
! CHECK:       omp.yield(%[[IZERO]] : i32)
! CHECK:     } combiner {
! CHECK:       arith.addi
! CHECK:     }

program test_no_init_intrinsic
  implicit none
  integer :: a, i
  real :: r
  complex :: c

  !$omp declare reduction(+: integer: omp_out = omp_out + omp_in)
  !$omp declare reduction(+: real: omp_out = omp_out + omp_in)
  !$omp declare reduction(+: complex: omp_out = omp_out + omp_in)

  a = 0
  r = 0.0
  c = (0.0, 0.0)

  ! Test integer reduction without initializer
  ! CHECK: omp.wsloop {{.*}} reduction(@add_reduction_i32
  !$omp parallel do reduction(+: a)
  do i = 1, 10
    a = a + i
  end do
  !$omp end parallel do

  ! Test real reduction without initializer
  ! CHECK: omp.wsloop {{.*}} reduction(@add_reduction_f32
  !$omp parallel do reduction(+: r)
  do i = 1, 10
    r = r + real(i)
  end do
  !$omp end parallel do

  ! Test complex reduction without initializer
  ! CHECK: omp.wsloop {{.*}} reduction(@add_reduction_z32
  !$omp parallel do reduction(+: c)
  do i = 1, 10
    c = c + cmplx(real(i), 0.0)
  end do
  !$omp end parallel do

  print *, a, r, c
end program
