// see ShaderPrimitive.h
// ShaderPrimitive.cpp -- every body below is a few instructions in the original (addresses per function).
#include "clientGraphics/ShaderPrimitive.h"

#include "AlterResult.h"

ShaderPrimitive::ShaderPrimitive() {}

ShaderPrimitive::~ShaderPrimitive() {}

void ShaderPrimitive::getCostEstimate(int &, int &, float &) const {}

float ShaderPrimitive::alter(float) { return AlterResult::cms_keepNoAlter; }      // fld

void ShaderPrimitive::setCustomizationData(CustomizationData *) {}
void ShaderPrimitive::addCustomizationVariables(CustomizationData &) const {}
void ShaderPrimitive::calculateSkinnedGeometryNow() {}
void ShaderPrimitive::setSkinningMode(SkinningMode) {}
bool ShaderPrimitive::isReady() const { return true; }                            // mov al, 1
bool ShaderPrimitive::collide(const Vector &, const Vector &, CollisionInfo &) const { return false; }   // xor al, al; ret 0xc

SoftwareBlendSkeletalShaderPrimitive *ShaderPrimitive::asSoftwareBlendSkeletalShaderPrimitive() { return nullptr; }
SoftwareBlendSkeletalShaderPrimitive const *ShaderPrimitive::asSoftwareBlendSkeletalShaderPrimitive() const { return nullptr; }
TextureRendererShaderPrimitive *ShaderPrimitive::asTextureRendererShaderPrimitive() { return nullptr; }
TextureRendererShaderPrimitive const *ShaderPrimitive::asTextureRendererShaderPrimitive() const { return nullptr; }
