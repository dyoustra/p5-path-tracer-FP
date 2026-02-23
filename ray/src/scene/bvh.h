#pragma once

#include <algorithm>
#include <memory>
#include <vector>
#include <string>
#include <iostream>
#include <fstream>
#include <sstream>

#include "bbox.h"
#include "ray.h"
#include <glm/vec3.hpp>

// Templated Bounding Volume Hierarchy for spatial acceleration.
// works for both Geometry* (obj->intersect) and TrimeshFace* (face->intersectLocal).
template <typename T>
class BVHNode {
    
    enum class Heuristic {
        SPATIAL_MEDIAN,
        OBJECT_MEDIAN,
    };

private:
    static const Heuristic heuristic = Heuristic::OBJECT_MEDIAN;
    BoundingBox bbox;
    T object = nullptr;
    std::unique_ptr<BVHNode<T>> left;
    std::unique_ptr<BVHNode<T>> right;

    // Recursively builds a string representation of the BVH tree.
    // prefix: the indentation/connector string for the current line
    // childPrefix: the prefix to pass down to children for alignment
    // depth: current depth in the tree (root = 0)
    void debugHelper(std::ostringstream& oss, const std::string& prefix,
                     const std::string& childPrefix, int depth) const {
        glm::dvec3 mn = bbox.getMin();
        glm::dvec3 mx = bbox.getMax();
        oss << prefix << "[depth=" << depth << "] "
            << (isLeaf() ? "LEAF " : "")
            << "bbox[(" << mn[0] << "," << mn[1] << "," << mn[2]
            << ")-(" << mx[0] << "," << mx[1] << "," << mx[2] << ")]"
            << "\n";

        if (left && right) {
            left->debugHelper(oss, childPrefix + "\u251C\u2500\u2500 ", childPrefix + "\u2502   ", depth + 1);
            right->debugHelper(oss, childPrefix + "\u2514\u2500\u2500 ", childPrefix + "    ", depth + 1);
        } else if (left) {
            left->debugHelper(oss, childPrefix + "\u2514\u2500\u2500 ", childPrefix + "    ", depth + 1);
        } else if (right) {
            right->debugHelper(oss, childPrefix + "\u2514\u2500\u2500 ", childPrefix + "    ", depth + 1);
        }
    }

    void build(std::vector<T>& objects) {
        // base case
        assert(!objects.empty());
        if (objects.size() == 1) {
            object = objects[0];
            bbox = object->getBoundingBox();
            return;
        }

        // compute bounding box across all objects
        BoundingBox bigBBox = BoundingBox();
        for (auto& obj : objects) {
            bigBBox.merge(obj->getBoundingBox());
        }
        // find the longest axis
        int longestAxis = bigBBox.getLongestAxis();

        std::vector<T> leftObjects;
        std::vector<T> rightObjects;
        switch (heuristic) {
            case Heuristic::SPATIAL_MEDIAN:
                splitSpatialMedian(objects, bigBBox, longestAxis, leftObjects, rightObjects);
                break;
            case Heuristic::OBJECT_MEDIAN:
                splitObjectMedian(objects, longestAxis, leftObjects, rightObjects);
                break;
        }

        // recursively build left and right subtrees
        if (!leftObjects.empty()) {
            left = std::make_unique<BVHNode<T>>(std::move(leftObjects));
        }
        if (!rightObjects.empty()) {
            right = std::make_unique<BVHNode<T>>(std::move(rightObjects));
        }
        bbox = bigBBox;
    }
    
    void splitSpatialMedian(std::vector<T>& objects, BoundingBox& bigBBox, int longestAxis,
                            std::vector<T>& leftObjects, std::vector<T>& rightObjects) {
        double median = bigBBox.getCenter()[longestAxis];
        for (auto& obj : objects) {
            if (obj->getBoundingBox().getMin()[longestAxis] < median) {
                leftObjects.push_back(obj);
            } else {
                rightObjects.push_back(obj);
            }
        }

        // fallback: if all objects ended up on one side, force a split
        if (leftObjects.empty()) {
            leftObjects.push_back(rightObjects.back());
            rightObjects.pop_back();
        } else if (rightObjects.empty()) {
            rightObjects.push_back(leftObjects.back());
            leftObjects.pop_back();
        }
    }

    void splitObjectMedian(std::vector<T>& objects, int longestAxis,
                           std::vector<T>& leftObjects, std::vector<T>& rightObjects) {
        std::sort(objects.begin(), objects.end(), [&](const T& a, const T& b) {
            return a->getBoundingBox().getCenter()[longestAxis]
                 < b->getBoundingBox().getCenter()[longestAxis];
        });

        size_t mid = objects.size() / 2;
        leftObjects.assign(objects.begin(), objects.begin() + mid);
        rightObjects.assign(objects.begin() + mid, objects.end());
    }

public:
    BVHNode(std::vector<T> objs) {
        build(objs);
    }
    bool isLeaf() const { return this->object; }

    // Prints the BVH tree structure. If filename is provided, writes to that file;
    // otherwise prints to stdout.
    void debug(const std::string& filename = "") const {
        std::ostringstream oss;
        debugHelper(oss, "", "", 0);

        if (filename.empty()) {
            std::cout << oss.str();
        } else {
            std::ofstream out(filename);
            if (out.is_open()) {
                out << oss.str();
                std::cout << "BVH debug tree written to " << filename << std::endl;
            } else {
                std::cerr << "Failed to open " << filename << " for writing." << std::endl;
            }
        }
    }

    // Works like scene intersect, where info is returned through the isect object
    // Returns true if an intersection is found, false otherwise
    // We'll go recursively
    bool intersect(ray& r, isect& i) const {
        double tmin, tmax;
        // base cases
        if (!this->bbox.intersect(r, tmin, tmax)) {
            return false; // ray misses the bounding box
        }
        if (this->isLeaf()) {
            if (this->object->intersect(r, i)) {
                // intersection found with the object.
                // isect object updated in the object's intersect method
                return true;
            }
            // hit our bounding box, but no intersection with the object
            return false;
        }
        
        // recursive cases
        isect current_i;
        bool hit = false;
        if (this->left && this->left->intersect(r, current_i)) {
            if (!hit || current_i.getT() < i.getT()) {
                i = current_i;
                hit = true;
            }
        }
        
        if (this->right && this->right->intersect(r, current_i)) {
            if (!hit || current_i.getT() < i.getT()) {
                i = current_i;
                hit = true;
            }
        }
        return hit;
    }
    
};
