## Parkere math 
THis is the math library of the parkere software. The functionality consists of parsing, analyzing and handling the data received from API components, into a format that is suitable for display at the UI components.

Currently the math library holds good logic in estimating the occupancy level in parking **polygons** defined by parking areas received from Tampere APIs.
The estimation formula is based on traffic data received from traffic light API, which delivers information on traffic per timeunit averages at multiple traffic light intersections around Tampere.
The traffic amounts are then mapped to coordinate locations with traffic heading directions, providing information on what direction what amount of vehicles are going.
This estimation is then used as an input for parking estimation calculator, which weights traffic from multiple different measurement points based on distance and other factors,
to form an estimation of how does traffic amounts at different points affect parking space availability for this parking area **polygon**.
AFter the calculation has been done, the gathered estimated effects of traffic amounts form the final estimation for the **polygon** that is to be displayed in the UI.

### Library component
This math library could be bundled up to be an actual library component (in a SW mindset), to be included if necessary.

TBD if making this a .dll would have any benefit whatsoever,  but creating a math library object in some higher caller might be a design pattern to be implemented

### Notes
* Current calculations dont have baseline information on how many spaces are available at every parking area
* Residential baseline of traffic amounts cannot yet be calculated/estimated as there is data missing
* THe calculations are based on cardinal directions, without a street mapping function, possibly affecting estimates by some margin

### TODO
* Lots of stuff when the traffic light API starts to work again
