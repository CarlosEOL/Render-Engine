#include "ObjectLoader.h"

#include <iostream>
#include <vector>
#include <memory>
#include <functional>
#include <cmath>
#include <glm/common.hpp>
#include <glm/geometric.hpp>

// TinyObjLoader.CC (OBJ) //
// https://github.com/tinyobjloader/tinyobjloader/blob/release/tiny_obj_loader.cc
#include <fstream>
#include "tiny_obj_loader.h"

// Assimp (FBX)
#include <assimp/cimport.h>
#include <assimp/scene.h>
#include <assimp/postprocess.h>
#include <assimp/material.h>

namespace {
using Material=ObjectLoader::Material;
float legacyRoughness(float shininess) {
  // Match the width of the legacy specular lobe. GGX alpha is roughness squared.
  return shininess>1.f ? std::pow(2.f/(shininess+2.f),.25f) : .55f;
}

void appendRange(ObjectLoader::Ranges& ranges,int first,int count,Material m) {
  if (!count) return;
  for (int i=0;i<3;++i)
    m.base[i]=std::isfinite(m.base[i]) ? glm::clamp(m.base[i],0.f,1.f) : .72f;
  m.metallic=std::isfinite(m.metallic) ? glm::clamp(m.metallic,0.f,1.f) : 0.f;
  m.roughness=std::isfinite(m.roughness) ? glm::clamp(m.roughness,.115f,1.f) : .55f;
  if (!ranges.empty()) {
    auto& last=ranges.back();
    if (last.first+last.count==first && last.material.base==m.base &&
        last.material.roughness==m.roughness && last.material.metallic==m.metallic) {
      last.count+=count;
      return;
    }
  }
  ranges.push_back({first,count,m});
}

Material assimpMaterial(const aiMaterial* source) {
  Material m;
  aiColor4D color;
  if (aiGetMaterialColor(source,AI_MATKEY_BASE_COLOR,&color)==AI_SUCCESS ||
      aiGetMaterialColor(source,AI_MATKEY_COLOR_DIFFUSE,&color)==AI_SUCCESS)
    m.base={color.r,color.g,color.b};
  ai_real factor;
  if (aiGetMaterialFloat(source,AI_MATKEY_METALLIC_FACTOR,&factor)==AI_SUCCESS)
    m.metallic=factor;
  if (aiGetMaterialFloat(source,AI_MATKEY_ROUGHNESS_FACTOR,&factor)==AI_SUCCESS)
    m.roughness=factor;
  else if (aiGetMaterialFloat(source,AI_MATKEY_SHININESS,&factor)==AI_SUCCESS)
    m.roughness=legacyRoughness(factor);
  return m;
}
}

bool ObjectLoader::LoadOBJ(const std::string &path,
                           std::vector<float> &outVertices, glm::vec3 &center, Ranges* ranges) {
  tinyobj::attrib_t attrib;
  std::vector<tinyobj::shape_t> shapes;
  std::vector<tinyobj::material_t> materials;
  std::string err;

  std::ifstream objFile(path);
  if (!objFile.is_open()) {
    std::cerr << "Failed to open file: " << path << std::endl;
    return false;
  }

  tinyobj::MaterialFileReader reader(path.substr(0,path.find_last_of("/\\")+1));

  bool ret =
      tinyobj::LoadObj(&attrib, &shapes, &materials, &err, &objFile, &reader);

  if (!err.empty())
    std::cerr << "[tinyobj error] " << err << std::endl;
  if (!ret)
    return false;

  glm::vec3 min(FLT_MAX), max(-FLT_MAX);

  outVertices.clear();
  if (ranges) ranges->clear();
  std::vector<Material> finishes;
  for (const auto& m:materials) {
    const float roughness=m.roughness>0 ? m.roughness : legacyRoughness(m.shininess);
    finishes.push_back({{m.diffuse[0],m.diffuse[1],m.diffuse[2]},roughness,m.metallic});
  }
  for (const auto& shape:shapes) {
    const auto& mesh=shape.mesh;
    if (mesh.indices.size()%3!=0) return false;
    for (size_t i=0;i<mesh.indices.size();i+=3) {
      glm::vec3 p[3];
      for (int j=0;j<3;++j) {
        const size_t index=mesh.indices[i+j].vertex_index;
        if (index>=attrib.vertices.size()/3) return false;
        const auto* v=&attrib.vertices[index*3];
        p[j]={v[0],v[1],v[2]};
      }
      const auto face=glm::cross(p[1]-p[0],p[2]-p[0]);
      if (ranges) {
        const size_t id=i/3<mesh.material_ids.size() ? mesh.material_ids[i/3] : -1;
        appendRange(*ranges,int(outVertices.size()/6),3,id<finishes.size()?finishes[id]:Material{});
      }
      for (int j=0;j<3;++j) {
        const size_t index=mesh.indices[i+j].normal_index;
        auto n=face;
        if (index<attrib.normals.size()/3) {
          const auto* v=&attrib.normals[index*3];
          const glm::vec3 specified(v[0],v[1],v[2]);
          if (glm::dot(specified,specified)>1e-16f) n=specified;
        }
        const float length2=glm::dot(n,n);
        n=std::isfinite(length2) && length2>0 ? n/std::sqrt(length2) : glm::vec3(0,1,0);
        min=glm::min(min,p[j]);
        max=glm::max(max,p[j]);
        outVertices.insert(outVertices.end(),{p[j].x,p[j].y,p[j].z,n.x,n.y,n.z});
      }
    }
  }

  if (outVertices.empty()) return false;
  center = (min + max) * 0.5f;

  return true;
}

bool ObjectLoader::LoadFBX(const std::string &path,
                           std::vector<float> &outVertices, glm::vec3 &center, Ranges* ranges) {
  // The C API keeps the vendor DLL's C++ runtime/STL ABI private. This also
  // allows the optimized engine to use the installed Debug Assimp DLL safely.
  std::unique_ptr<const aiScene, decltype(&aiReleaseImport)> imported(
      aiImportFile(path.c_str(),
                   aiProcess_Triangulate | aiProcess_GenSmoothNormals |
                       aiProcess_JoinIdenticalVertices |
                       aiProcess_CalcTangentSpace | aiProcess_FlipUVs),
      &aiReleaseImport);
  const aiScene *scene = imported.get();

  if (!scene || !scene->HasMeshes() || !scene->mRootNode) {
    std::cerr << "[Assimp error] Failed to load: " << path << std::endl;
    return false;
  }

  glm::vec3 min(FLT_MAX), max(-FLT_MAX);
  outVertices.clear();
  if (ranges) ranges->clear();
  std::function<void(const aiNode *, const aiMatrix4x4 &)> visit;
  visit = [&](const aiNode *node, const aiMatrix4x4 &parent) {
    const aiMatrix4x4 transform = parent * node->mTransformation;
    aiMatrix3x3 normalTransform(transform);
    normalTransform.Inverse().Transpose();
    for (unsigned int item = 0; item < node->mNumMeshes; ++item) {
      const aiMesh *mesh = scene->mMeshes[node->mMeshes[item]];
      const int first=int(outVertices.size()/6);
      // Iterate faces, not vertex count: the old loop could read past
      // mFaces whenever a mesh had more vertices than triangles.
      for (unsigned int faceIndex = 0; faceIndex < mesh->mNumFaces;
           ++faceIndex) {
        const auto &face = mesh->mFaces[faceIndex];
        if (face.mNumIndices != 3)
          continue;
        for (unsigned int j = 0; j < 3; ++j) {
          const auto index = face.mIndices[j];
          const auto p = transform * mesh->mVertices[index];
          auto n = mesh->HasNormals() ? normalTransform * mesh->mNormals[index]
                                      : aiVector3D(0, 1, 0);
          if (!std::isfinite(n.SquareLength()) || n.SquareLength() < 1e-12f)
            n = {0, 1, 0};
          else
            n.Normalize();
          min = glm::min(min, glm::vec3(p.x, p.y, p.z));
          max = glm::max(max, glm::vec3(p.x, p.y, p.z));
          outVertices.insert(outVertices.end(), {p.x, p.y, p.z, n.x, n.y, n.z});
        }
      }
      if (ranges) {
        const auto id=mesh->mMaterialIndex;
        appendRange(*ranges,first,int(outVertices.size()/6)-first,
                    id<scene->mNumMaterials ? assimpMaterial(scene->mMaterials[id]) : Material{});
      }
    }
    for (unsigned int child = 0; child < node->mNumChildren; ++child)
      visit(node->mChildren[child], transform);
  };
  visit(scene->mRootNode, aiMatrix4x4());
  if (outVertices.empty())
    return false;
  center = (min + max) * 0.5f;
  return true;
}
