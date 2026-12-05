#include "vectorization/m_f32_4x4/type.h"

#include "vectorization/constants/values/one_w.h"
#include "vectorization/constants/values/one_x.h"
#include "vectorization/constants/values/one_y.h"
#include "vectorization/constants/values/one_z.h"
#include "vectorization/v_f32_4/constants.h"

#include <array>
#include <cassert>

namespace vectorization {

  m_f32_4x4::m_f32_4x4() noexcept
      : row0(OneX<RowVectorType>()), row1(OneY<RowVectorType>()),
        row2(OneZ<RowVectorType>()), row3(OneW<RowVectorType>()) {
  }

  m_f32_4x4::m_f32_4x4(
      const RowVectorType &row0In, const RowVectorType &row1In,
      const RowVectorType &row2In, const RowVectorType &row3In
  ) noexcept
      : row0(row0In), row1(row1In), row2(row2In), row3(row3In) {
  }

  m_f32_4x4::m_f32_4x4(const RowVectorType::PackedType &row) noexcept
      : row0(row), row1(row), row2(row), row3(row) {
  }

  m_f32_4x4::m_f32_4x4(const RowVectorType &row) noexcept : row0(row), row1(row), row2(row), row3(row) {
  }

  m_f32_4x4::m_f32_4x4(const std::array<ValueType, SIZE> &data) noexcept
      : row0(&data[VectorIndices::X * COLUMNS]), row1(&data[VectorIndices::Y * COLUMNS]),
        row2(&data[VectorIndices::Z * COLUMNS]), row3(&data[VectorIndices::W * COLUMNS]) {
  }

  m_f32_4x4::m_f32_4x4(const ValueType *const values) noexcept
      : row0(values + VectorIndices::X * COLUMNS), row1(values + VectorIndices::Y * COLUMNS),
        row2(values + VectorIndices::Z * COLUMNS), row3(values + VectorIndices::W * COLUMNS) {
  }

  m_f32_4x4 &m_f32_4x4::operator=(const RowVectorType::PackedType &row) noexcept {
    row0 = row;
    row1 = row;
    row2 = row;
    row3 = row;
    return *this;
  }

  m_f32_4x4::ValueType &m_f32_4x4::operator[](const int index) noexcept {
    assert(static_cast<int>(VectorIndices::X) <= index && static_cast<ASizeT>(index) < m_f32_4x4::SIZE);
    return reinterpret_cast<ValueType *const>(this)[index];
  }

  const m_f32_4x4::ValueType &m_f32_4x4::operator[](const int index) const noexcept {
    assert(static_cast<int>(VectorIndices::X) <= index && static_cast<ASizeT>(index) < m_f32_4x4::SIZE);
    return reinterpret_cast<const ValueType *const>(this)[index];
  }

  m_f32_4x4::ValueType &m_f32_4x4::operator[](const ASizeT index) noexcept {
    assert(index < m_f32_4x4::SIZE);
    return reinterpret_cast<ValueType *const>(this)[index];
  }

  const m_f32_4x4::ValueType &m_f32_4x4::operator[](const ASizeT index) const noexcept {
    assert(index < m_f32_4x4::SIZE);
    return reinterpret_cast<const ValueType *const>(this)[index];
  }
}
