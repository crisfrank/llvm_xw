// RUN: %clang_cc1 -std=hlsl202x -finclude-default-header -x hlsl -triple \
// RUN:   dxil-pc-shadermodel6.3-library %s -emit-llvm -disable-llvm-passes \
// RUN:   -o - | FileCheck %s

// CHECK: define hidden noundef i1 @
// CHECK: %hlsl.isnan = call i1 @llvm.dx.isnan.f32(
// CHECK: ret i1 %hlsl.isnan
bool test_isnan_double(double p0) { return isnan(p0); }
// CHECK: define hidden noundef <2 x i1> @
// CHECK: %hlsl.isnan = call <2 x i1> @llvm.dx.isnan.v2f32
// CHECK: ret <2 x i1> %hlsl.isnan
bool2 test_isnan_double2(double2 p0) { return isnan(p0); }
// CHECK: define hidden noundef <3 x i1> @
// CHECK: %hlsl.isnan = call <3 x i1> @llvm.dx.isnan.v3f32
// CHECK: ret <3 x i1> %hlsl.isnan
bool3 test_isnan_double3(double3 p0) { return isnan(p0); }
// CHECK: define hidden noundef <4 x i1> @
// CHECK: %hlsl.isnan = call <4 x i1> @llvm.dx.isnan.v4f32
// CHECK: ret <4 x i1> %hlsl.isnan
bool4 test_isnan_double4(double4 p0) { return isnan(p0); }
// CHECK: define {{.*}}hidden noundef <2 x i1> @
// CHECK: %hlsl.isnan = call <2 x i1> @llvm.dx.isnan.v2f32
// CHECK: ret <2 x i1> %hlsl.isnan
bool1x2 test_isnan_double1x2(double1x2 p0) { return isnan(p0); }
// CHECK: define {{.*}}hidden noundef <3 x i1> @
// CHECK: %hlsl.isnan = call <3 x i1> @llvm.dx.isnan.v3f32
// CHECK: ret <3 x i1> %hlsl.isnan
bool1x3 test_isnan_double1x3(double1x3 p0) { return isnan(p0); }
// CHECK: define {{.*}}hidden noundef <4 x i1> @
// CHECK: %hlsl.isnan = call <4 x i1> @llvm.dx.isnan.v4f32
// CHECK: ret <4 x i1> %hlsl.isnan
bool1x4 test_isnan_double1x4(double1x4 p0) { return isnan(p0); }
// CHECK: define {{.*}}hidden noundef <2 x i1> @
// CHECK: %hlsl.isnan = call <2 x i1> @llvm.dx.isnan.v2f32
// CHECK: ret <2 x i1> %hlsl.isnan
bool2x1 test_isnan_double2x1(double2x1 p0) { return isnan(p0); }
// CHECK: define {{.*}}hidden noundef <4 x i1> @
// CHECK: %hlsl.isnan = call <4 x i1> @llvm.dx.isnan.v4f32
// CHECK: ret <4 x i1> %hlsl.isnan
bool2x2 test_isnan_double2x2(double2x2 p0) { return isnan(p0); }
// CHECK: define {{.*}}hidden noundef <6 x i1> @
// CHECK: %hlsl.isnan = call <6 x i1> @llvm.dx.isnan.v6f32
// CHECK: ret <6 x i1> %hlsl.isnan
bool2x3 test_isnan_double2x3(double2x3 p0) { return isnan(p0); }
// CHECK: define {{.*}}hidden noundef <8 x i1> @
// CHECK: %hlsl.isnan = call <8 x i1> @llvm.dx.isnan.v8f32
// CHECK: ret <8 x i1> %hlsl.isnan
bool2x4 test_isnan_double2x4(double2x4 p0) { return isnan(p0); }
// CHECK: define {{.*}}hidden noundef <3 x i1> @
// CHECK: %hlsl.isnan = call <3 x i1> @llvm.dx.isnan.v3f32
// CHECK: ret <3 x i1> %hlsl.isnan
bool3x1 test_isnan_double3x1(double3x1 p0) { return isnan(p0); }
// CHECK: define {{.*}}hidden noundef <6 x i1> @
// CHECK: %hlsl.isnan = call <6 x i1> @llvm.dx.isnan.v6f32
// CHECK: ret <6 x i1> %hlsl.isnan
bool3x2 test_isnan_double3x2(double3x2 p0) { return isnan(p0); }
// CHECK: define {{.*}}hidden noundef <9 x i1> @
// CHECK: %hlsl.isnan = call <9 x i1> @llvm.dx.isnan.v9f32
// CHECK: ret <9 x i1> %hlsl.isnan
bool3x3 test_isnan_double3x3(double3x3 p0) { return isnan(p0); }
// CHECK: define {{.*}}hidden noundef <12 x i1> @
// CHECK: %hlsl.isnan = call <12 x i1> @llvm.dx.isnan.v12f32
// CHECK: ret <12 x i1> %hlsl.isnan
bool3x4 test_isnan_double3x4(double3x4 p0) { return isnan(p0); }
// CHECK: define {{.*}}hidden noundef <4 x i1> @
// CHECK: %hlsl.isnan = call <4 x i1> @llvm.dx.isnan.v4f32
// CHECK: ret <4 x i1> %hlsl.isnan
bool4x1 test_isnan_double4x1(double4x1 p0) { return isnan(p0); }
// CHECK: define {{.*}}hidden noundef <8 x i1> @
// CHECK: %hlsl.isnan = call <8 x i1> @llvm.dx.isnan.v8f32
// CHECK: ret <8 x i1> %hlsl.isnan
bool4x2 test_isnan_double4x2(double4x2 p0) { return isnan(p0); }
// CHECK: define {{.*}}hidden noundef <12 x i1> @
// CHECK: %hlsl.isnan = call <12 x i1> @llvm.dx.isnan.v12f32
// CHECK: ret <12 x i1> %hlsl.isnan
bool4x3 test_isnan_double4x3(double4x3 p0) { return isnan(p0); }
// CHECK: define {{.*}}hidden noundef <16 x i1> @
// CHECK: %hlsl.isnan = call <16 x i1> @llvm.dx.isnan.v16f32
// CHECK: ret <16 x i1> %hlsl.isnan
bool4x4 test_isnan_double4x4(double4x4 p0) { return isnan(p0); }
