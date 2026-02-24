## Names
Noah Schell (nts645) and Danny Youstra (dpy87).

## Required Features
All required features have been completed! A few design decisions are that for distance attenuation, we clamp to [0, 1]. Also, refraction rays do reflect off the back face of an object with both a reflective and refractive material. 

### Acceleration Data Structure - BVH

We decided to create a BVH partition tree to speed up ray-object colission. Our tree logic lives in `bvh.h`, which is built by `scene.cpp` and `trimesh.cpp`. Each `BVHNode` is a generic template type, which `scene` uses to fill in different object types at the leaves of it's object tree, and `trimesh` uses to store `trimeshFaces`.

Each `BVHNode` contains the bounding box that surrounds the bounding box of all of its dececendant nodes. It only contains a pointer to an object if that node is a leaf, to reduce the memory overhead of keeping object lists at every node. We also ensure that the generic types passed into `BVHNode` at creation are C++ unique pointers, doing automatic reference counting and deconstruction for us. This shouldn't be a problem for regular image generation, as the memory is reclaimed by the OS after each re-render anyway, but could show up when using the GUI many times in a row. It would especially be an issue to not use unique pointers (memory leak) if we implemented animation, which we intended to do before running out of time.

To debug, I created a debug helper method that prints the output of the `scene` and `Trimesh` BVH trees, two per render, when `RayTracer.cpp`'s `debugMode` is set to true. We used this to help determine a good heuristic for most of the test scenes, trying between picking a spacial median to split the space on (along the longest axis for AABBs). We ended up deciding that Object Median splitting resulted in the most clearly balanced trees, although that may differ with more adversarial scenes.

### Textures and CubeMaps

We implemented textures and cube maps as described in lecture and the spec, including bilinear interpolation.

## Extra Credit

### Adaptive Supersampling Anti-Aliasing

Our program makes use of TraceUI's `AaThreshold` to implement *adaptive* Supersampling Anti-Aliasing. `AaThreshold` desides whether the color difference (aggregated among all color channels) between neighboring pixels is large enough to warrant anti-aliasing. Neighboring pixels include the pixels directly above, below, and to the side of the current pixel. If the difference is below the threshold, the pixel supersampling is skipped to save compute. If above, simple averaging is used like normal to anti-alias the pixel.

To test and grade this feature, the `AaThreshold` variable may be set in the render json option file as `aa_threshold: x`, passed into the command line with -j. The value defaults to 100, as per the starter code, but if you'd like to compare behavior with the required non-adaptive anti-aliasing method, you may set `aa_threshold` to zero. For easy comparison, we recommend comparing the same scene with aa_threshold set to 0 and 500. The difference in number of noticable jaggies should be fairly stark.

You may also use the GUI to test our anti-aliasing and set `AaThreshold`. We've fixed the bug in the starter code for that.

### Stochastic Supersampling (anti-aliasing)

Stochastic supersampling was a small change to our initial implementation of taking AA pixel supersampling by shooting through the center of each subpixel in the grid. Now, we simply have C++'s random library pick us a two numbers in the range [0,1), one for x and one for y, and scale that to the supersampling box for a stochastic position in which to shoot the subray. It works pretty well! You can see good effects on the edges of circles when rendering with regular supersampling vs stochastic.

### Portals 

Portals are implemented as another geometry primitive. in `portal.h` and `portal.cpp` live the implementation, including intersection code, bounding box code (both fairly similar to those in `square.h/square.cpp`), and the code for flipping a ray incoming into one portal and outgoing from another (the original portal's target). We support two types of portal shapes: rectangle and circle, and allow use of the material information in `Geometry` to draw images onto the portal. The object transform information gives us the relevant orthonormal vector information that allows us to find the correct vector direction when transferring a ray from incoming into one portal and outgoing to another.

### Adaptive Termination 

To run adaptive termination, set the `Threshold (x 0.001)` slider in the GUI to a value greater than 0. This will cause rays to terminate when their contribution to the final pixel color is less than the threshold. 

In Milestone 1, we kept track of the contribution of a ray as return values from our functions (i.e. we did NOT use the thresh paramater for traceRay nor the attenuation field of the ray objects). So, to implement adaptive termination, we populated the thresh parameter to traceRay() and periodically (after imporant calculations like shading, refraction contribution, etc.) update the rays attenuation field to be the current contribution of the ray to the final pixel color. We appropriately pass down the information as we trace recursive rays. 

A recommended scene to see adaptive termination is the "box_cyl_transp_shadow" scene, where internal refraction rays have smaller contributions. 

### Trasnlucent Emissive Objects 

We implemented translucent emissive objects integrating the emissive contribution of the object across distance the ray travels inside the object. We used LLM assistance to understand the math for this part (ex: rendering equation, Radiative Transfer Equation, etc.) but the implementation is our own. We modified the shadowAttenuation() and traceRay() to handle this feature.

There are example scenes to see this feature in scenes/trans_emissive/. You can also refer to our creative scene to see this feature. 


### Creative Scene 

We created a creative scene based on La La Land! We used a combination of features, including cube maps, translucent emissive objects, and portals. The scene is located in scenes/cinema. 

As a duo, we recently saw La La Land and wanted to incorporate some of the magic into our Ray Tracer. We used a CubeMap for the starry sky, and we created a nice soft lamp modeled as a translucent emissive object. We used portals to create the illusion of an large, open space where the characters would "dance among the stars," see their reflections, and ponder on the future.  

We learned how to use the .ray file format to create the scene as well. This scene also nicely shows off features from Milestone 1 that we are proud of, such as our implementation of refraction and reflections, and our implementation of textures (the floor is textured).

## Custom Scenes

Refer to scenes/cinema and scenes/trans_emissive for custom scenes we created to test our features.