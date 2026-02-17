#include "trimesh.h"
#include <algorithm>
#include <assert.h>
#include <cmath>
#include <float.h>
#include <string.h>
#include "../ui/TraceUI.h"
extern TraceUI *traceUI;
extern TraceUI *traceUI;

using namespace std;

Trimesh::~Trimesh() {
  for (auto f : faces)
    delete f;
}

// must add vertices, normals, and materials IN ORDER
void Trimesh::addVertex(const glm::dvec3 &v) { vertices.emplace_back(v); }

void Trimesh::addNormal(const glm::dvec3 &n) { normals.emplace_back(n); }

void Trimesh::addColor(const glm::dvec3 &c) { vertColors.emplace_back(c); }

void Trimesh::addUV(const glm::dvec2 &uv) { uvCoords.emplace_back(uv); }

// Returns false if the vertices a,b,c don't all exist
bool Trimesh::addFace(int a, int b, int c) {
  int vcnt = vertices.size();

  if (a >= vcnt || b >= vcnt || c >= vcnt)
    return false;

  TrimeshFace *newFace = new TrimeshFace(this, a, b, c);
  if (!newFace->degen)
    faces.push_back(newFace);
  else
    delete newFace;

  // Don't add faces to the scene's object list so we can cull by bounding
  // box
  return true;
}

// Check to make sure that if we have per-vertex materials or normals
// they are the right number.
const char *Trimesh::doubleCheck() {
  if (!vertColors.empty() && vertColors.size() != vertices.size())
    return "Bad Trimesh: Wrong number of vertex colors.";
  if (!uvCoords.empty() && uvCoords.size() != vertices.size())
    return "Bad Trimesh: Wrong number of UV coordinates.";
  if (!normals.empty() && normals.size() != vertices.size())
    return "Bad Trimesh: Wrong number of normals.";

  return 0;
}

bool Trimesh::intersectLocal(ray &r, isect &i) const {
  bool have_one = false;
  for (auto face : faces) {
    isect cur;
    if (face->intersectLocal(r, cur)) {
      if (!have_one || (cur.getT() < i.getT())) {
        i = cur;
        have_one = true;
      }
    }
  }
  if (!have_one)
    i.setT(1000.0);
  return have_one;
}

bool TrimeshFace::intersect(ray &r, isect &i) const {
  return intersectLocal(r, i);
}


// Intersect ray r with the triangle abc.  If it hits returns true,
// and put the parameter in t and the barycentric coordinates of the
// intersection in u (alpha) and v (beta).
bool TrimeshFace::intersectLocal(ray &r, isect &i) const {
  double denom = glm::dot(r.getDirection(), this->normal);
  if (denom == 0) { // ray is parallel to the plane
    return false;
  }
  double t = ( this->dist - glm::dot(this->normal, r.getPosition()) ) / denom;
  // Because other intersectLocals do this
  if (t < RAY_EPSILON) {
    return false;
  }
  // Get intersection point
  glm::dvec3 P = r.at(t);
  glm::dvec3 A = this->parent->vertices[this->ids[0]];
  glm::dvec3 B = this->parent->vertices[this->ids[1]];
  glm::dvec3 C = this->parent->vertices[this->ids[2]];
  // double ineq1 = glm::dot(glm::cross(B - A, P - A), this->normal);
  // double ineq2 = glm::dot(glm::cross(C - B, P - B), this->normal);
  // double ineq3 = glm::dot(glm::cross(A - C, P - C), this->normal);
  // bool intersect = ineq1 >= 0 && ineq2 >= 0 && ineq3 >= 0;
  glm::dvec2 bary = getBarycentrics(P);
  // assert(baryIsInside(bary) == intersect); 
  bool intersect = baryIsInside(bary);
  if (!intersect) {
    return false;
  }

  // set intersection information
  i.setT(t);
  i.setObject(this->parent);

  // NORMAL CALCULATION
  glm::dvec3 finalNormal = this->normal;
  if (this->parent->vertNorms && !this->parent->normals.empty()) {
    // barycentric interpolation of vertex normals 
    double areaABC = glm::length(glm::cross(B - A, C - A));
    double areaPBC = glm::length(glm::cross(B - P, C - P));
    double areaPCA = glm::length(glm::cross(C - P, A - P));
    double alpha = areaPBC / areaABC;
    double beta = areaPCA / areaABC;
    double gamma = 1.0 - alpha - beta;
    finalNormal = alpha * this->parent->normals[this->ids[0]] + 
                              beta  * this->parent->normals[this->ids[1]] + 
                              gamma * this->parent->normals[this->ids[2]];
  }
  i.setN(glm::normalize(finalNormal));

  // To determine the color of an intersection, use the following rules:
  if (!this->parent->uvCoords.empty()) {
    /*
    - If the parent mesh has non-empty `uvCoords`, barycentrically interpolate
       the UV coordinates of the three vertices of the face, then assign it to
       the intersection using i.setUVCoordinates().
    */
    double areaABC = glm::length(glm::cross(B - A, C - A));
    double areaPBC = glm::length(glm::cross(B - P, C - P));
    double areaPCA = glm::length(glm::cross(C - P, A - P));
    double alpha = areaPBC / areaABC;
    double beta = areaPCA / areaABC;
    double gamma = 1.0 - alpha - beta;
    glm::dvec2 uv = alpha * this->parent->uvCoords[this->ids[0]] + 
                    beta  * this->parent->uvCoords[this->ids[1]] + 
                    gamma * this->parent->uvCoords[this->ids[2]];
    i.setUVCoordinates(uv);
  } else if (!this->parent->vertColors.empty()) { // check that this is else if and not just if
    /*
     - Otherwise, if the parent mesh has non-empty `vertexColors`,
       barycentrically interpolate the colors from the three vertices of the
       face. Create a new material by copying the parent's material, set the
       diffuse color of this material to the interpolated color, and then 
       assign this material to the intersection.
    */
    double areaABC = glm::length(glm::cross(B - A, C - A));
    double areaPBC = glm::length(glm::cross(B - P, C - P));
    double areaPCA = glm::length(glm::cross(C - P, A - P));
    double alpha = areaPBC / areaABC;
    double beta = areaPCA / areaABC;
    double gamma = 1.0 - alpha - beta;
    glm::dvec3 color = alpha * this->parent->vertColors[this->ids[0]] + 
                       beta  * this->parent->vertColors[this->ids[1]] + 
                       gamma * this->parent->vertColors[this->ids[2]];
    Material m = this->parent->getMaterial();
    m.setDiffuse(color);
    i.setMaterial(m);
  } else {
    // - If neither is true, assign the parent's material to the intersection.
    i.setMaterial(this->parent->getMaterial()); 
  }
 
  return true;
}

// Once all the verts and faces are loaded, per vertex normals can be
// generated by averaging the normals of the neighboring faces.
void Trimesh::generateNormals() {
  int cnt = vertices.size();
  normals.resize(cnt);
  std::vector<int> numFaces(cnt, 0);

  for (auto face : faces) {
    glm::dvec3 faceNormal = face->getNormal();

    for (int i = 0; i < 3; ++i) {
      normals[(*face)[i]] += faceNormal;
      ++numFaces[(*face)[i]];
    }
  }

  for (int i = 0; i < cnt; ++i) {
    if (numFaces[i])
      normals[i] /= numFaces[i];
  }

  vertNorms = true;
}

const glm::dvec2 TrimeshFace::getBarycentrics(const glm::dvec3 &C) const {
    // Helper function to calculate barycentric coordinates
    
    // Find points of triangle
    glm::dvec3 p1 = this->parent->vertices[ids[0]];
    glm::dvec3 p2 = this->parent->vertices[ids[1]];
    glm::dvec3 p3 = this->parent->vertices[ids[2]];

    /* 
    Some math from lecture slides: 
      c = (1 - m2 - m3)p1 + m2*p2 + m3*p3
      c - p1 = m2(p2 - p1) + m3(p3 - p1)

      So, now we can express this as a matrix equation: 
      c - p1 = [p2 - p1, p3 - p1] [m2, m3]^T

      We can solve: 
      [m2, m3]^T = [p2 - p1, p3 - p1]^-1 [c - p1]

      (u, v) = (m2, m3)

      (note, we play an algebra trick to get a solvable system; see slides)

      interpret these as weighted point sums or point in edge coordinates
    
      properties: 
        -- 0 <= m_i <= 1
        -- 0 <= m2 + m3 <= 1 
        -- p1, p2, p3 are (0, 0), (1, 0), (0, 1) in barycentric coordinates
        -- unique for any inside point
          -- if u or v is negative, point is outside edge
          -- if u + v > 1, point is outside edge
      

      Two line matrices: 
      m1 = (p2 - p1) * (p2 - p1), (p3 - p1) * (p2 - p1)  ^ T    (c - p1) * (p2 - p1) 
      m2 = (p2 - p1) * (p3 - p1), (p3 - p1) * (p3 - p1)         (c - p1) * (p3 - p1)
    */
    
    // collecting variables (naming convention: a_b means the vector from b to a, a - b)
    glm::dvec3 p2_p1 = p2 - p1; 
    glm::dvec3 p3_p1 = p3 - p1;
    glm::dvec3 c_p1 = C - p1;
    
    // calculations
    glm::mat2x2 m(glm::dot(p2_p1, p2_p1), glm::dot(p2_p1, p3_p1), glm::dot(p3_p1, p2_p1), glm::dot(p3_p1, p3_p1));
    glm::mat2x2 m_inv = glm::inverse(m);
    glm::dvec2 rhs(glm::dot(c_p1, p2_p1), glm::dot(c_p1, p3_p1));
    glm::dvec2 barycentrics = m_inv * rhs;
    return barycentrics;
  }