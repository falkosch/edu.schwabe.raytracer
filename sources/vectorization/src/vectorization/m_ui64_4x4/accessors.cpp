#include "vectorization/m_ui64_4x4/accessors.h"

#include "vectorization/v_ui64_4/blends.h"
#include "vectorization/v_ui64_4/swizzled_blends.h"
#include "vectorization/v_ui64_4/swizzles.h"

namespace vectorization {
  namespace {
    // a.x b.x a.y b.y
    v_ui64_4 interleaveXY(const v_ui64_4 &a, const v_ui64_4 &b) noexcept {
      return swizzledBlend<
          VectorIndices::X, VectorIndices::X, VectorIndices::Y, VectorIndices::Y, false, true, false, true>(a, b);
    }

    // a.z b.z a.w b.w
    v_ui64_4 interleaveZW(const v_ui64_4 &a, const v_ui64_4 &b) noexcept {
      return swizzledBlend<
          VectorIndices::Z, VectorIndices::Z, VectorIndices::W, VectorIndices::W, false, true, false, true>(a, b);
    }
  }

  template <>
  m_ui64_4x4::RowVectorType row<VectorIndices::X>(const m_ui64_4x4 &matrix) noexcept {
    return matrix.row0;
  }

  template <>
  m_ui64_4x4::RowVectorType row<VectorIndices::Y>(const m_ui64_4x4 &matrix) noexcept {
    return matrix.row1;
  }

  template <>
  m_ui64_4x4::RowVectorType row<VectorIndices::Z>(const m_ui64_4x4 &matrix) noexcept {
    return matrix.row2;
  }

  template <>
  m_ui64_4x4::RowVectorType row<VectorIndices::W>(const m_ui64_4x4 &matrix) noexcept {
    return matrix.row3;
  }

  template <>
  m_ui64_4x4 replaceRow<VectorIndices::X>(const m_ui64_4x4 &matrix, const m_ui64_4x4::RowVectorType &row) noexcept {
    return m_ui64_4x4(row, matrix.row1, matrix.row2, matrix.row3);
  }

  template <>
  m_ui64_4x4 replaceRow<VectorIndices::Y>(const m_ui64_4x4 &matrix, const m_ui64_4x4::RowVectorType &row) noexcept {
    return m_ui64_4x4(matrix.row0, row, matrix.row2, matrix.row3);
  }

  template <>
  m_ui64_4x4 replaceRow<VectorIndices::Z>(const m_ui64_4x4 &matrix, const m_ui64_4x4::RowVectorType &row) noexcept {
    return m_ui64_4x4(matrix.row0, matrix.row1, row, matrix.row3);
  }

  template <>
  m_ui64_4x4 replaceRow<VectorIndices::W>(const m_ui64_4x4 &matrix, const m_ui64_4x4::RowVectorType &row) noexcept {
    return m_ui64_4x4(matrix.row0, matrix.row1, matrix.row2, row);
  }

  template <>
  m_ui64_4x4::ColumnVectorType column<VectorIndices::X>(const m_ui64_4x4 &matrix) noexcept {
    return xy_xy(interleaveXY(matrix.row0, matrix.row1), interleaveXY(matrix.row2, matrix.row3));
  }

  template <>
  m_ui64_4x4::ColumnVectorType column<VectorIndices::Y>(const m_ui64_4x4 &matrix) noexcept {
    return zw_zw(interleaveXY(matrix.row0, matrix.row1), interleaveXY(matrix.row2, matrix.row3));
  }

  template <>
  m_ui64_4x4::ColumnVectorType column<VectorIndices::Z>(const m_ui64_4x4 &matrix) noexcept {
    return xy_xy(interleaveZW(matrix.row0, matrix.row1), interleaveZW(matrix.row2, matrix.row3));
  }

  template <>
  m_ui64_4x4::ColumnVectorType column<VectorIndices::W>(const m_ui64_4x4 &matrix) noexcept {
    return zw_zw(interleaveZW(matrix.row0, matrix.row1), interleaveZW(matrix.row2, matrix.row3));
  }

  template <>
  m_ui64_4x4
  replaceColumn<VectorIndices::X>(const m_ui64_4x4 &matrix, const m_ui64_4x4::ColumnVectorType &column) noexcept {
    return m_ui64_4x4(
        blend<true, false, false, false>(matrix.row0, xxxx(column)),
        blend<true, false, false, false>(matrix.row1, yyyy(column)),
        blend<true, false, false, false>(matrix.row2, zzzz(column)),
        blend<true, false, false, false>(matrix.row3, wwww(column))
    );
  }

  template <>
  m_ui64_4x4
  replaceColumn<VectorIndices::Y>(const m_ui64_4x4 &matrix, const m_ui64_4x4::ColumnVectorType &column) noexcept {
    return m_ui64_4x4(
        blend<false, true, false, false>(matrix.row0, xxxx(column)),
        blend<false, true, false, false>(matrix.row1, yyyy(column)),
        blend<false, true, false, false>(matrix.row2, zzzz(column)),
        blend<false, true, false, false>(matrix.row3, wwww(column))
    );
  }

  template <>
  m_ui64_4x4
  replaceColumn<VectorIndices::Z>(const m_ui64_4x4 &matrix, const m_ui64_4x4::ColumnVectorType &column) noexcept {
    return m_ui64_4x4(
        blend<false, false, true, false>(matrix.row0, xxxx(column)),
        blend<false, false, true, false>(matrix.row1, yyyy(column)),
        blend<false, false, true, false>(matrix.row2, zzzz(column)),
        blend<false, false, true, false>(matrix.row3, wwww(column))
    );
  }

  template <>
  m_ui64_4x4
  replaceColumn<VectorIndices::W>(const m_ui64_4x4 &matrix, const m_ui64_4x4::ColumnVectorType &column) noexcept {
    return m_ui64_4x4(
        blend<false, false, false, true>(matrix.row0, xxxx(column)),
        blend<false, false, false, true>(matrix.row1, yyyy(column)),
        blend<false, false, false, true>(matrix.row2, zzzz(column)),
        blend<false, false, false, true>(matrix.row3, wwww(column))
    );
  }
}
