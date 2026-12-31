#include "raytracing/scene/Camera.h"
#include "../../stdafx.h"

namespace raytracer
{
  Camera::Camera() noexcept
    : projectionMatrix(Identity<MFloat4x4>()), viewMatrix(Zero<MFloat4x4>())
  {
    resetView();
  }

  Camera::~Camera() = default;

  void Camera::setProjection(const Float& fov, const Float2& screenSize, const Float2& projectionPlanes) noexcept
  {
    projectionMatrix = perspectiveFov(fov, x(screenSize), y(screenSize), x(projectionPlanes), y(projectionPlanes));
    updateView();
  }

  void Camera::resetView() noexcept
  {
    viewMatrix = Identity<MFloat4x4>();
    updateView();
  }

  const MFloat4x4& Camera::getViewMatrix() const noexcept
  {
    return viewMatrix;
  }

  void Camera::setViewMatrix(const MFloat4x4& matrix) noexcept
  {
    viewMatrix = matrix;
    updateView();
  }

  void Camera::translate(const Float3& viewTranslation) noexcept
  {
    const MFloat4x4 transViewMatrix = transpose(this->viewMatrix);
    this->viewMatrix =
      transpose(replaceRow<VectorIndices::W>(transViewMatrix, transViewMatrix.row3 + convert<Float4>(viewTranslation)));
    updateView();
  }

  void Camera::rotate(const Float3& yawPitchRoll) noexcept
  {
    const MFloat4x4 rotateMatrix = vectorization::rotate(
      vectorization::rotate(
        vectorization::rotate(Identity<MFloat4x4>(), z(yawPitchRoll), OneZ<Float4>()), y(yawPitchRoll),
        OneX<Float4>()
      ), // Switch of X and Y rotation vectors is okay
      x(yawPitchRoll), OneY<Float4>()
    );
    this->viewMatrix = rotateMatrix * this->viewMatrix;
    updateView();
  }

  void Camera::scale(const Float3& scaleIn) noexcept
  {
    const MFloat4x4 scaleMatrix = vectorization::scale(Identity<MFloat4x4>(), scaleIn);
    this->viewMatrix = this->viewMatrix * scaleMatrix;
    updateView();
  }

  Float4 Camera::getWorldPosition() const noexcept
  {
    return worldPosition;
  }

  Float4 Camera::getVFNearFromCamera() const noexcept
  {
    return vfNearFromCamera;
  }

  Float4 Camera::getVFFarFromCamera() const noexcept
  {
    return vfFarFromCamera;
  }

  Float4 Camera::getVFNearTopLeft() const noexcept
  {
    return worldPosition + vfNearFromCamera;
  }

  Float4 Camera::getVFNearRightDirection() const noexcept
  {
    return vfNearRightDirection;
  }

  Float4 Camera::getVFNearBottomDirection() const noexcept
  {
    return vfNearBottomDirection;
  }

  Float4 Camera::getVFFarTopLeft() const noexcept
  {
    return worldPosition + vfFarFromCamera;
  }

  Float4 Camera::getVFFarRightDirection() const noexcept
  {
    return vfFarRightDirection;
  }

  Float4 Camera::getVFFarBottomDirection() const noexcept
  {
    return vfFarBottomDirection;
  }

  void Camera::updateView() noexcept
  {
    const MFloat4x4 tViewMatrix = this->viewMatrix;
    // the planes as seen from the camera, by its view without the translation
    const MFloat4x4 turnedOnly = transpose(replaceRow<VectorIndices::W>(transpose(tViewMatrix), OneW<Float4>()));
    const MFloat4x4 tInverseViewProjectionMatrix = inverse(this->projectionMatrix * turnedOnly);

    this->worldPosition = inverse(tViewMatrix) * OneW<Float4>();

    // extents of the viewport
    const auto NearZ = OneZ<Float4>();
    const auto FarZ = Zero<Float4>();
    const auto viewportExtends = Two<Float4>();

    const Float4 viewportOffset = viewportExtends * Half<Float4>();
    const Float4 viewportScale = Two<Float4>() / viewportExtends;
    const Float4 viewport = xy_xy(viewportOffset, viewportScale);

    const Float4 nearTopLeft = unproject(NearZ, tInverseViewProjectionMatrix, viewport);
    const Float4 farTopLeft = unproject(FarZ, tInverseViewProjectionMatrix, viewport);

    this->vfNearFromCamera = zeroW(nearTopLeft);
    this->vfFarFromCamera = zeroW(farTopLeft);
    this->vfNearRightDirection =
      unproject(x_yzw(viewportExtends, NearZ), tInverseViewProjectionMatrix, viewport) - nearTopLeft;
    this->vfNearBottomDirection =
      unproject(blend<true, false, true, true>(viewportExtends, NearZ), tInverseViewProjectionMatrix, viewport)
      - nearTopLeft;
    this->vfFarRightDirection =
      unproject(x_yzw(viewportExtends, FarZ), tInverseViewProjectionMatrix, viewport) - farTopLeft;
    this->vfFarBottomDirection =
      unproject(blend<true, false, true, true>(viewportExtends, FarZ), tInverseViewProjectionMatrix, viewport)
      - farTopLeft;
  }
}
