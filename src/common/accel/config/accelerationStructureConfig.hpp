#pragma once

#include "common/accel/builders/BVHBuilder.hpp"
#include "common/accel/builders/MedianSplit.hpp"

#include "common/accel/nodes/BVHNode.hpp"

// =========================================================
// Split policies
// =========================================================
// How a range of primitives is divided in two while the tree is built.
//   BVH_SPLIT_MEDIAN  median of the primitive count: fast to build
//   BVH_SPLIT_SAH     binned SAH: slower to build, better traversal
//
// These names are the values accepted by BLAS_BVH_SPLIT and TLAS_BVH_SPLIT.

#define BVH_SPLIT_MEDIAN 1
#define BVH_SPLIT_SAH    2

// =========================================================
// Configuration (width 2 to 32, split policy)
// =========================================================
// Chosen per side (client / server) and per structure (BLAS / TLAS) in
// CMakeLists.txt, which defines these on each target (and passes the client
// widths to the shaders too). They are deliberately not defined on
// game_common, so client and server can differ.

#ifndef BLAS_BVH_WIDTH
    #error "BLAS_BVH_WIDTH must be defined by the target (see CMakeLists.txt)"
#endif

#ifndef TLAS_BVH_WIDTH
    #error "TLAS_BVH_WIDTH must be defined by the target (see CMakeLists.txt)"
#endif

#ifndef BLAS_BVH_SPLIT
    #error "BLAS_BVH_SPLIT must be defined by the target (see CMakeLists.txt)"
#endif

#ifndef TLAS_BVH_SPLIT
    #error "TLAS_BVH_SPLIT must be defined by the target (see CMakeLists.txt)"
#endif

//*======================
//* BLAS
//*======================

#if BLAS_BVH_SPLIT == BVH_SPLIT_SAH
    #include "common/accel/builders/BinnedSAHSplit.hpp"
    using BLASSplitPolicy = BinnedSAHSplit;
#elif BLAS_BVH_SPLIT == BVH_SPLIT_MEDIAN
    using BLASSplitPolicy = MedianSplit;
#else
    #error "BLAS_BVH_SPLIT must be BVH_SPLIT_MEDIAN or BVH_SPLIT_SAH"
#endif

using DefaultBLASNode = BVHNode<BLAS_BVH_WIDTH>;
using DefaultBLASBuilder = BVHBuilder<DefaultBLASNode, BLASSplitPolicy>;

//*======================
//* TLAS
//*======================

#if TLAS_BVH_SPLIT == BVH_SPLIT_SAH
    #include "common/accel/builders/BinnedSAHSplit.hpp"
    using TLASSplitPolicy = BinnedSAHSplit;
#elif TLAS_BVH_SPLIT == BVH_SPLIT_MEDIAN
    using TLASSplitPolicy = MedianSplit;
#else
    #error "TLAS_BVH_SPLIT must be BVH_SPLIT_MEDIAN or BVH_SPLIT_SAH"
#endif

using DefaultTLASNode = BVHNode<TLAS_BVH_WIDTH>;
using DefaultTLASBuilder = BVHBuilder<DefaultTLASNode, TLASSplitPolicy>;

// The GLSL node structs in bvh.glsl must have exactly these sizes (std430).
static_assert(bvhNodeLayoutOk<BLAS_BVH_WIDTH>, "BLAS node size does not match the GLSL struct");
static_assert(bvhNodeLayoutOk<TLAS_BVH_WIDTH>, "TLAS node size does not match the GLSL struct");