#pragma once

#include <vector>


// Templated Bounding Volume Hierarchy for spatial acceleration.
// works for both Geometry* (obj->intersect) and TrimeshFace* (face->intersectLocal).
template <typename T>
class BVHNode {

private:
    BoundingBox bbox;
    T* object;
    BVHNode<T>* left;
    BVHNode<T>* right;
    
    static void build(std::vector<T>& objects) {
        // base case
        if (objects.empty()) return;
        if (objects.size() == 1) {
            object = objects[0];
            bbox = object->getBoundingBox();
            left = nullptr;
            right = nullptr;
            return;
        }
        
        // compute bounding box across all objects
        BoundingBox bigBBox = BoundingBox();
        for (auto& obj : objects) {
            bigBBox.merge(obj->getBoundingBox());
        }
            
        // find the longest axis
        int longestAxis = bigBBox.getLongestAxis();
        
        // split objects into two groups along the longest axis\
        // easy idea: split into two groups 
        std::vector<T> leftObjects;
        std::vector<T> rightObjects;
        
        
        // recursively build left and right subtrees
        left = new BVHNode<T>(leftObjects);
        right = new BVHNode<T>(rightObjects);
        object = nullptr;
        bbox = bigBBox;
    }
    
    ~BVHNode(){};

public:
    BVHNode(std::vector<T> objs) {
        if (!objs.empty()) {
            build(objs);
        }
    }
    bool isLeaf() const { return this->left == nullptr && this->right == nullptr; }
    
    bool intersect(ray& r, isect& i) const {}
    
};
