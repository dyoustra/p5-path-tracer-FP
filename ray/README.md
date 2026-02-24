## Names
Noah Schell (nts645) and Danny Youstra (dpy87).

## Required Features
All required features have been completed! A few design decisions are that for distance attenuation, we clamp to [0, 1]. Also, refraction rays do reflect off the back face of an object with both a reflective and refractive material. 

### Acceleration Data Structure

<TODO: DANNY>

### Textures and CubeMaps

We implemented textures and cube maps as described in lecture and the spec, including bilinear interpolation.

## Extra Credit

### Adaptive Supersampling Anti-Aliasing

Our program makes use of TraceUI's `AaThreshold` to implement *adaptive* Supersampling Anti-Aliasing. `AaThreshold` desides whether the color difference (aggregated among all color channels) between neighboring pixels is large enough to warrant anti-aliasing. Neighboring pixels include the pixels directly above, below, and to the side of the current pixel. If the difference is below the threshold, the pixel supersampling is skipped to save compute. If above, simple averaging is used like normal to anti-alias the pixel.

To test and grade this feature, the `AaThreshold` variable may be set in the render json option file as `aa_threshold: x`, passed into the command line with -j. The value defaults to 100, as per the starter code, but if you'd like to compare behavior with the required non-adaptive anti-aliasing method, you may set `aa_threshold` to zero. For easy comparison, we recommend comparing the same scene with aa_threshold set to 0 and 500. The difference in number of noticable jaggies should be fairly stark.

You may also use the GUI to test our anti-aliasing and set `AaThreshold`. We've fixed the bug in the starter code for that.

### Stochastic Supersampling (anti-aliasing)

<TODO: DANNY>

### Portals 

<TODO: DANNY>

### Adaptive Termination 

<TODO: NOAH>

### Trasnlucent Emissive Objects 

<TODO: NOAH>

### Creative Scene 

<TODO: DANNY>