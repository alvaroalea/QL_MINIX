; ACAD.PAT - patterns for HATCH, in the format of AutoCAD: it can be changed or replaced by another
;
; *NAME, description
; angle, x, y, dx, dy, dashes: > 0 pen down, < 0 pen up, 0 a dot (six at most)
;
; The lines go in the direction of the angle. x,y is a point of the first one, and the next one is
; dx further along it, and dy to its side. In inches: for a drawing in mm, scale 25.4
*ANSI31, Iron, brick and stone masonry
45, 0,0, 0,.125
*ANSI32, Steel
45, 0,0, 0,.375
45, .176776695,0, 0,.375
*ANSI33, Bronze, brass and copper
45, 0,0, 0,.25
45, .176776695,0, 0,.25, .125,-.0625
*ANSI34, Plastic and rubber
45, 0,0, 0,.75
45, .176776695,0, 0,.75
45, .353553391,0, 0,.75
45, .530330086,0, 0,.75
*ANSI35, Fire brick and refractory
45, 0,0, 0,.25
45, .176776695,0, 0,.25, .3125,-.0625,0,-.0625
*ANSI36, Marble, slate and glass
45, 0,0, .21875,.125, .3125,-.0625,0,-.0625
*ANSI37, Lead, zinc, and insulation
45, 0,0, 0,.125
135, 0,0, 0,.125
*ANSI38, Aluminum
45, 0,0, 0,.125
135, 0,0, .25,.125, .3125,-.1875
*LINE, Horizontal lines
0, 0,0, 0,.125
*NET, Horizontal and vertical lines
0, 0,0, 0,.125
90, 0,0, 0,.125
*NET3, Lines at 0, 60 and 120 degrees
0, 0,0, 0,.125
60, 0,0, 0,.125
120, 0,0, 0,.125
*DASH, Dashed lines
0, 0,0, .125,.125, .125,-.125
*DOTS, Dots
0, 0,0, .03125,.0625, 0,-.0625
*BRICK, Brick wall
0, 0,0, 0,.25
90, 0,0, 0,.5, .25,-.25
90, .25,0, 0,.5, -.25,.25
*CROSS, Small crosses
0, 0,0, .25,.25, .125,-.375
90, .0625,-.0625, .25,.25, .125,-.375
*SQUARE, Small squares
0, 0,0, 0,.125, .125,-.125
90, 0,0, 0,.125, .125,-.125
*ANGLE, Angle steel
0, 0,0, 0,.275, .2,-.075
90, 0,0, 0,.275, .2,-.075
*STEEL, Steel, pairs of lines
45, 0,0, 0,.125
45, 0,.0625, 0,.125
*EARTH, Ground
0, 0,0, .25,.25, .25,-.25
0, 0,.09375, .25,.25, .25,-.25
0, 0,.1875, .25,.25, .25,-.25
90, .03125,.21875, .25,.25, .25,-.25
90, .125,.21875, .25,.25, .25,-.25
90, .21875,.21875, .25,.25, .25,-.25
*HONEY, Honeycomb
0, 0,0, .1875,.108253175, .125,-.25
120, 0,0, .1875,.108253175, .125,-.25
60, 0,0, .1875,.108253175, -.25,.125
*TRIANG, Triangles
60, 0,0, .1875,.324759526, .1875,-.1875
120, 0,0, .1875,.324759526, .1875,-.1875
0, -.09375,.162379763, .1875,.324759526, .1875,-.1875
*ZIGZAG, Steps
0, 0,0, .125,.125, .125,-.125
90, .125,0, .125,.125, .125,-.125
*INSUL, Insulation
0, 0,0, 0,.375
0, 0,.125, 0,.375, .125,-.125
0, 0,.25, 0,.375, .125,-.125
*CLAY, Clay
0, 0,0, 0,.1875
0, 0,.03125, 0,.1875
0, 0,.0625, 0,.1875
0, 0,.125, 0,.1875, .1875,-.125
*WOOD, Boards
0, 0,0, 0,.25
0, .1,.0625, .3,.25, .6,-.2,.15,-.25
0, .5,.15, .45,.25, .4,-.3,.25,-.25
