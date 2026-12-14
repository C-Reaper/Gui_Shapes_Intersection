#include "/home/codeleaded/System/Static/Library/WindowEngine.h"
#include "/home/codeleaded/System/Static/Library/Splines.h"
#include "/home/codeleaded/System/Static/Library/TransformedView.h"
#include "/home/codeleaded/System/Static/Library/Geometry.h"
#include "/home/codeleaded/System/Static/Library/Poly.h"
#include "/home/codeleaded/System/Static/Library/Sprite.h"
#include "/home/codeleaded/System/Static/Library/Shape2D.h"
#include <stdint.h>
#include <string.h>

#define SHAPE_RECT                  0
#define SHAPE_LINE                  1
#define SHAPE_CIRCLE                2
#define SHAPE_ELLIPSE               3
#define SHAPE_ROUNDED               4
#define SHAPE_BEZIER                5
#define SHAPE_CUBIC                 6
#define SHAPE_SPLINE                7
#define SHAPE_TRIANGLE              8
#define SHAPE_POLYGON               9
#define SHAPE_SPRITE                10
#define SHAPE_POINT                 11
#define SHAPE_TYPE_COUNT            12

#define SHAPE_RENDER_WIRE           0
#define SHAPE_RENDER_FILL           1
#define SHAPE_RENDER_ALPHA          2
#define SHAPE_RENDER_TEXTURE        3
#define SHAPE_RENDER_TEXTURE_ALPHA  4
#define SHAPE_RENDER_GLASS          5
#define SHAPE_RENDER_COUNT          6

#define SHAPE_BOUNDARY_SAMPLES      64
#define SHAPE_PICK_RADIUS           0.18f
#define SHAPE_RENDER_VARIANTS       2
#define SHAPE_GLASS_EDGE_WIDTH      50.0f

typedef struct Shape {
    unsigned int type;
    unsigned int points;
    Vec2* Memory;
    unsigned int color;
    unsigned int renderMode;
    unsigned int renderVariant;
    unsigned int spriteMode;
    Sprite* texture;
    char useTexture;
} Shape;

Rect ScreenRect;
TransformedView tv;
Vector shapes;
Vector CollisionPoints;
Sprite DemoTexture;
Sprite DemoTextureAlt;
unsigned int* GlassBackdrop = NULL;
int GlassBackdropWidth = 0;
int GlassBackdropHeight = 0;
Sprite* CurrentTexture = NULL;
Shape* SelectedShape = NULL;
Vec2* SelectedPoint = NULL;
Vec2 DragBefore;
int SelectedShapeIndex = -1;
unsigned int CurrentRenderMode = SHAPE_RENDER_WIRE;
unsigned int CurrentRenderVariant = 0;
unsigned int CurrentColor = 0xFFFF6B6B;
unsigned int CurrentSpriteMode = 0;
char CurrentUseTexture = 0;

static const unsigned int ShapeColors[] = {
    0xFFFF6B6B, 0xFF52D273, 0xFF56A8FF, 0xFFFFD166,
    0xFFC792EA, 0xFF5CE1E6, 0xFFFF9F43, 0xFFF4F4F4
};

static unsigned int Shape_PointCount(unsigned int type){
    switch(type){
        case SHAPE_RECT:
        case SHAPE_LINE:
        case SHAPE_CIRCLE:
        case SHAPE_ELLIPSE:
        case SHAPE_ROUNDED:
        case SHAPE_SPRITE:
            return 2U;
        case SHAPE_BEZIER:
            return 3U;
        case SHAPE_CUBIC:
        case SHAPE_SPLINE:
            return 4U;
        case SHAPE_POLYGON:
            return 5U;
        case SHAPE_TRIANGLE:
            return 3U;
        case SHAPE_POINT:
            return 1U;
        default:
            return 0U;
    }
}
static Vec2 Shape_CurvePoint(Shape* s,float t){
    if(s->type == SHAPE_BEZIER){
        BCurve curve = BCurve_New(s->Memory[0],s->Memory[1],s->Memory[2]);
        return BCurve_Point(&curve,t);
    }
    if(s->type == SHAPE_CUBIC){
        CubicBezier curve = CubicBezier_New(
            s->Memory[0],s->Memory[1],s->Memory[2],s->Memory[3]
        );
        return CubicBezier_Point(&curve,t);
    }
    return CRSpline_Calc(s->Memory[0],s->Memory[1],s->Memory[2],s->Memory[3],t);
}
static Shape2D Shape_Geometry(Shape* s,Vec2* storage,unsigned int capacity,char screenSpace){
    Shape2D_Type type = SHAPE2D_POINT;
    unsigned int count = s->points;
    Vec2 rounding = { 0.24f,0.24f };
    if(s->type == SHAPE_RECT || s->type == SHAPE_SPRITE) type = SHAPE2D_RECT;
    else if(s->type == SHAPE_LINE) type = SHAPE2D_LINE;
    else if(s->type == SHAPE_CIRCLE) type = SHAPE2D_CIRCLE;
    else if(s->type == SHAPE_ELLIPSE) type = SHAPE2D_ELLIPSE;
    else if(s->type == SHAPE_ROUNDED) type = SHAPE2D_ROUNDED_RECT;
    else if(s->type == SHAPE_TRIANGLE) type = SHAPE2D_TRIANGLE;
    else if(s->type == SHAPE_POLYGON) type = SHAPE2D_POLYGON;
    else if(s->type == SHAPE_BEZIER || s->type == SHAPE_CUBIC || s->type == SHAPE_SPLINE){
        type = SHAPE2D_PATH;
        count = SHAPE_BOUNDARY_SAMPLES + 1U;
    }

    if(!storage || capacity < count) return Shape2D_Make(type,NULL,0U,rounding);
    if(type == SHAPE2D_PATH){
        for(unsigned int i = 0;i<count;i++){
            const Vec2 point = Shape_CurvePoint(s,(float)i / (float)SHAPE_BOUNDARY_SAMPLES);
            storage[i] = screenSpace ? TransformedView_WorldScreenPos(&tv,point) : point;
        }
    }else{
        for(unsigned int i = 0;i<count;i++)
            storage[i] = s->Memory[i];
    }

    if(screenSpace && type != SHAPE2D_PATH){
        if(type == SHAPE2D_CIRCLE){
            const Vec2 center = TransformedView_WorldScreenPos(&tv,s->Memory[0]);
            const float radius = Vec2_Mag(Vec2_Sub(s->Memory[1],s->Memory[0]));
            Vec2 screenRadius = TransformedView_WorldScreenLength(&tv,(Vec2){ radius,radius });
            screenRadius.x = F32_Abs(screenRadius.x);
            screenRadius.y = F32_Abs(screenRadius.y);
            storage[0] = center;
            storage[1] = (Vec2){ center.x + screenRadius.x,center.y + screenRadius.y };
            type = SHAPE2D_ELLIPSE;
        }else if(type == SHAPE2D_ELLIPSE || type == SHAPE2D_ROUNDED_RECT){
            const Vec2 center = TransformedView_WorldScreenPos(&tv,s->Memory[0]);
            Vec2 radius = Vec2_Sub(s->Memory[1],s->Memory[0]);
            radius.x = F32_Abs(radius.x);
            radius.y = F32_Abs(radius.y);
            radius = TransformedView_WorldScreenLength(&tv,radius);
            storage[0] = center;
            storage[1] = (Vec2){ center.x + F32_Abs(radius.x),center.y + F32_Abs(radius.y) };
        }else{
            for(unsigned int i = 0;i<count;i++)
                storage[i] = TransformedView_WorldScreenPos(&tv,storage[i]);
        }
    }
    return Shape2D_Make(type,storage,count,rounding);
}
static Shape Shape_New(unsigned int type,Vec2 origin){
    Shape s = { 0 };
    s.type = type;
    s.points = Shape_PointCount(type);
    s.Memory = (Vec2*)calloc(s.points,sizeof(Vec2));
    s.color = CurrentColor;
    s.renderMode = CurrentRenderMode;
    s.renderVariant = CurrentRenderVariant;
    s.spriteMode = CurrentSpriteMode;
    s.texture = CurrentTexture;
    s.useTexture = CurrentUseTexture;
    if(!s.Memory) return s;

    switch(type){
        case SHAPE_LINE:
        case SHAPE_RECT:
        case SHAPE_SPRITE:
            s.Memory[0] = origin;
            s.Memory[1] = Vec2_Add(origin,(Vec2){ 3.0f,2.4f });
            break;
        case SHAPE_CIRCLE:
            s.Memory[0] = origin;
            s.Memory[1] = Vec2_Add(origin,(Vec2){ 2.0f,1.5f });
            break;
        case SHAPE_ELLIPSE:
        case SHAPE_ROUNDED:
            s.Memory[0] = origin;
            s.Memory[1] = Vec2_Add(origin,(Vec2){ 3.0f,1.8f });
            break;
        case SHAPE_BEZIER:
            s.Memory[0] = origin;
            s.Memory[1] = Vec2_Add(origin,(Vec2){ 2.0f,-2.0f });
            s.Memory[2] = Vec2_Add(origin,(Vec2){ 4.0f,0.0f });
            break;
        case SHAPE_CUBIC:
        case SHAPE_SPLINE:
            s.Memory[0] = origin;
            s.Memory[1] = Vec2_Add(origin,(Vec2){ 1.0f,-2.0f });
            s.Memory[2] = Vec2_Add(origin,(Vec2){ 3.0f,-2.0f });
            s.Memory[3] = Vec2_Add(origin,(Vec2){ 4.0f,0.0f });
            break;
        case SHAPE_TRIANGLE:
            s.Memory[0] = origin;
            s.Memory[1] = Vec2_Add(origin,(Vec2){ 4.0f,0.0f });
            s.Memory[2] = Vec2_Add(origin,(Vec2){ 2.0f,3.0f });
            break;
        case SHAPE_POLYGON:
            s.Memory[0] = Vec2_Add(origin,(Vec2){ 2.0f,0.0f });
            s.Memory[1] = Vec2_Add(origin,(Vec2){ 4.0f,1.2f });
            s.Memory[2] = Vec2_Add(origin,(Vec2){ 3.2f,3.8f });
            s.Memory[3] = Vec2_Add(origin,(Vec2){ 2.0f,4.8f });
            s.Memory[4] = Vec2_Add(origin,(Vec2){ 0.8f,3.8f });
            break;
        case SHAPE_POINT:
            s.Memory[0] = origin;
            break;
        default:
            break;
    }
    return s;
}
static unsigned int Shape_AlphaColor(unsigned int color){
    return (color & 0x00FFFFFFU) | 0x88000000U;
}
static void Shape_RenderAlphaFill(Shape* s,const Shape2D* geometry,Vec2 screenLo,Vec2 screenSize);
static void Shape_RenderSprite(Shape* s,Vec2 p,Vec2 d);

typedef struct Shape_GlassEdge {
    Vec2 start;
    Vec2 delta;
    float inverseLengthSquared;
} Shape_GlassEdge;

static char Shape_GlassContainsPoint(const Shape2D* geometry,Vec2 point){
    if(geometry->type == SHAPE2D_TRIANGLE && geometry->count == 3U){
        const Vec2 a = geometry->points[0];
        const Vec2 b = geometry->points[1];
        const Vec2 c = geometry->points[2];
        const float area = (b.x - a.x) * (c.y - a.y) -
                           (b.y - a.y) * (c.x - a.x);
        if(area == 0.0f) return 0;
        const float ab = (b.x - a.x) * (point.y - a.y) -
                         (b.y - a.y) * (point.x - a.x);
        const float bc = (c.x - b.x) * (point.y - b.y) -
                         (c.y - b.y) * (point.x - b.x);
        const float ca = (a.x - c.x) * (point.y - c.y) -
                         (a.y - c.y) * (point.x - c.x);
        return area > 0.0f
            ? ab >= 0.0f && bc >= 0.0f && ca >= 0.0f
            : ab <= 0.0f && bc <= 0.0f && ca <= 0.0f;
    }
    return Shape2D_ContainsPoint(geometry,point);
}

static float Shape_GlassEdgeDistance(
    const Shape2D* geometry,const Shape_GlassEdge* edges,unsigned int count,
    Vec2 point,Vec2* nearest
){
    if(geometry->type == SHAPE2D_CIRCLE){
        const Vec2 center = geometry->points[0];
        const Vec2 delta = Vec2_Sub(point,center);
        const float distance = Vec2_Mag(delta);
        const float radius = Vec2_Mag(Vec2_Sub(geometry->points[1],center));
        if(distance > 0.0f)
            *nearest = Vec2_Add(center,Vec2_Mulf(delta,radius / distance));
        else
            *nearest = Vec2_Add(center,(Vec2){ radius,0.0f });
        return F32_Abs(radius - distance);
    }
    if(geometry->type == SHAPE2D_ELLIPSE){
        const Vec2 center = geometry->points[0];
        const Vec2 radii = Vec2_Sub(geometry->points[1],center);
        const float rx = F32_Abs(radii.x);
        const float ry = F32_Abs(radii.y);
        const Vec2 delta = Vec2_Sub(point,center);
        const float distance = Vec2_Mag(delta);
        if(rx <= 0.0f || ry <= 0.0f) return INFINITY;

        const float normalizedDistanceSquared =
            (delta.x * delta.x) / (rx * rx) +
            (delta.y * delta.y) / (ry * ry);
        if(normalizedDistanceSquared <= 0.000001f){
            if(rx <= ry)
                *nearest = Vec2_Add(center,(Vec2){ rx,0.0f });
            else
                *nearest = Vec2_Add(center,(Vec2){ 0.0f,ry });
            return F32_Min(rx,ry);
        }

        const float radialScale = 1.0f / sqrtf(normalizedDistanceSquared);
        *nearest = Vec2_Add(center,Vec2_Mulf(delta,radialScale));
        return distance * F32_Abs(1.0f - radialScale);
    }

    if(geometry->type == SHAPE2D_ROUNDED_RECT){
        const Vec2 center = geometry->points[0];
        const Vec2 boundsRadius = Vec2_Sub(geometry->points[1],center);
        const float halfWidth = F32_Abs(boundsRadius.x);
        const float halfHeight = F32_Abs(boundsRadius.y);
        const float minX = center.x - halfWidth;
        const float maxX = center.x + halfWidth;
        const float minY = center.y - halfHeight;
        const float maxY = center.y + halfHeight;
        const float cornerX = halfWidth * F32_Clamp(geometry->rounding.x,0.0f,1.0f);
        const float cornerY = halfHeight * F32_Clamp(geometry->rounding.y,0.0f,1.0f);
        float minDistanceSquared = INFINITY;

        const Vec2 candidates[] = {
            { F32_Clamp(point.x,minX + cornerX,maxX - cornerX),minY },
            { maxX,F32_Clamp(point.y,minY + cornerY,maxY - cornerY) },
            { F32_Clamp(point.x,minX + cornerX,maxX - cornerX),maxY },
            { minX,F32_Clamp(point.y,minY + cornerY,maxY - cornerY) }
        };
        for(unsigned int i = 0U;i<4U;i++){
            const float distanceSquared = Vec2_Mag2(Vec2_Sub(point,candidates[i]));
            if(distanceSquared < minDistanceSquared){
                minDistanceSquared = distanceSquared;
                *nearest = candidates[i];
            }
        }

        const char inCorner =
            (point.x < minX + cornerX || point.x > maxX - cornerX) &&
            (point.y < minY + cornerY || point.y > maxY - cornerY);
        if(cornerX > 0.0f && cornerY > 0.0f && inCorner){
            const float cornerCenterX = point.x < minX + cornerX
                ? minX + cornerX : maxX - cornerX;
            const float cornerCenterY = point.y < minY + cornerY
                ? minY + cornerY : maxY - cornerY;
            const Vec2 delta = {
                point.x - cornerCenterX,
                point.y - cornerCenterY
            };
            const float normalizedDistanceSquared =
                (delta.x * delta.x) / (cornerX * cornerX) +
                (delta.y * delta.y) / (cornerY * cornerY);
            if(normalizedDistanceSquared > 0.0f){
                const float radialScale = 1.0f / sqrtf(normalizedDistanceSquared);
                const Vec2 candidate = {
                    cornerCenterX + delta.x * radialScale,
                    cornerCenterY + delta.y * radialScale
                };
                const float distanceSquared = Vec2_Mag2(Vec2_Sub(point,candidate));
                if(distanceSquared < minDistanceSquared){
                    minDistanceSquared = distanceSquared;
                    *nearest = candidate;
                }
            }
        }
        return sqrtf(minDistanceSquared);
    }

    float minDistanceSquared = INFINITY;
    for(unsigned int i = 0U;i<count;i++){
        const Shape_GlassEdge edge = edges[i];
        const float t = edge.inverseLengthSquared > 0.0f
            ? F32_Clamp(Vec2_Dot(Vec2_Sub(point,edge.start),edge.delta) *
                edge.inverseLengthSquared,0.0f,1.0f)
            : 0.0f;
        const Vec2 candidate = Vec2_Add(edge.start,Vec2_Mulf(edge.delta,t));
        const float distanceSquared = Vec2_Mag2(Vec2_Sub(point,candidate));
        if(distanceSquared < minDistanceSquared){
            minDistanceSquared = distanceSquared;
            *nearest = candidate;
        }
    }
    return sqrtf(minDistanceSquared);
}
static unsigned int Shape_GlassMix(unsigned int foreground,unsigned int background,float amount){
    const float inverse = 1.0f - amount;
    const unsigned int red = (unsigned int)(
        (float)((foreground >> 16) & 0xFFU) * amount +
        (float)((background >> 16) & 0xFFU) * inverse
    );
    const unsigned int green = (unsigned int)(
        (float)((foreground >> 8) & 0xFFU) * amount +
        (float)((background >> 8) & 0xFFU) * inverse
    );
    const unsigned int blue = (unsigned int)(
        (float)(foreground & 0xFFU) * amount +
        (float)(background & 0xFFU) * inverse
    );
    return 0xFF000000U | (red << 16) | (green << 8) | blue;
}
static char Shape_EnsureGlassBackdrop(void){
    static int failedWidth = -1;
    static int failedHeight = -1;
    if(window.Width <= 0 || window.Height <= 0) return 0;
    if(GlassBackdrop && GlassBackdropWidth == window.Width &&
       GlassBackdropHeight == window.Height)
        return 1;

    const size_t width = (size_t)window.Width;
    const size_t height = (size_t)window.Height;
    if(width > SIZE_MAX / height || width * height > SIZE_MAX / sizeof(*GlassBackdrop)){
        if(failedWidth != window.Width || failedHeight != window.Height){
            fprintf(stderr,"[Shape]: glass backdrop dimensions are too large; glass uses alpha fallback\n");
            failedWidth = window.Width;
            failedHeight = window.Height;
        }
        return 0;
    }

    unsigned int* resized = (unsigned int*)realloc(
        GlassBackdrop,width * height * sizeof(*GlassBackdrop)
    );
    if(!resized){
        if(failedWidth != window.Width || failedHeight != window.Height){
            fprintf(stderr,"[Shape]: unable to resize glass backdrop buffer; glass uses alpha fallback\n");
            failedWidth = window.Width;
            failedHeight = window.Height;
        }
        return 0;
    }

    GlassBackdrop = resized;
    GlassBackdropWidth = window.Width;
    GlassBackdropHeight = window.Height;
    failedWidth = -1;
    failedHeight = -1;
    return 1;
}
static void Shape_RenderGlassFill(Shape* s,const Shape2D* geometry,Vec2 screenLo,Vec2 screenHi){
    if(!Shape_EnsureGlassBackdrop()){
        if(s->type == SHAPE_SPRITE)
            Shape_RenderSprite(s,screenLo,Vec2_Sub(screenHi,screenLo));
        else
            Shape_RenderAlphaFill(s,geometry,screenLo,Vec2_Sub(screenHi,screenLo));
        return;
    }

    const int x0 = (int)F32_Max(0.0f,floorf(screenLo.x));
    const int y0 = (int)F32_Max(0.0f,floorf(screenLo.y));
    const int x1 = (int)F32_Min((float)(window.Width - 1),ceilf(screenHi.x));
    const int y1 = (int)F32_Min((float)(window.Height - 1),ceilf(screenHi.y));
    if(x0 > x1 || y0 > y1) return;

    const unsigned int color = Shape_AlphaColor(s->color);
    const unsigned int reflectionTint = (s->color & 0x00FFFFFFU) | 0x30000000U;
    const size_t screenWidth = (size_t)window.Width;
    const unsigned int boundaryCount = Shape2D_BoundaryCount(geometry);
    Shape_GlassEdge edges[SHAPE_BOUNDARY_SAMPLES];
    if(geometry->type != SHAPE2D_ROUNDED_RECT){
        for(unsigned int i = 0U;i<boundaryCount;i++){
            edges[i].start = Shape2D_BoundaryPoint(geometry,i);
            const Vec2 end = Shape2D_BoundaryPoint(
                geometry,(i + 1U) % boundaryCount
            );
            edges[i].delta = Vec2_Sub(end,edges[i].start);
            const float lengthSquared = Vec2_Mag2(edges[i].delta);
            edges[i].inverseLengthSquared = lengthSquared > 0.0f
                ? 1.0f / lengthSquared : 0.0f;
        }
    }

    const int edgePadding = (int)ceilf(SHAPE_GLASS_EDGE_WIDTH);
    const int copyX0 = x0 > edgePadding ? x0 - edgePadding : 0;
    const int copyY0 = y0 > edgePadding ? y0 - edgePadding : 0;
    const int copyX1 = (int)F32_Min(
        (float)(window.Width - 1),(float)(x1 + edgePadding)
    );
    const int copyY1 = (int)F32_Min(
        (float)(window.Height - 1),(float)(y1 + edgePadding)
    );
    const size_t copyWidth = (size_t)(copyX1 - copyX0 + 1);
    for(int y = copyY0;y<=copyY1;y++){
        const size_t offset = (size_t)y * screenWidth + (size_t)copyX0;
        memcpy(GlassBackdrop + offset,window.Buffer + offset,
            copyWidth * sizeof(*GlassBackdrop));
    }

    for(int y = y0;y<=y1;y++){
        for(int x = x0;x<=x1;x++){
            const Vec2 point = { (float)x + 0.5f,(float)y + 0.5f };
            if(!Shape_GlassContainsPoint(geometry,point)) continue;

            Vec2 nearest = point;
            const float edgeDistance = Shape_GlassEdgeDistance(
                geometry,edges,boundaryCount,point,&nearest
            );
            const size_t index = (size_t)y * screenWidth + (size_t)x;
            const unsigned int backdrop = GlassBackdrop[index];
            const unsigned int center = Render2D_BlendPixel(color,backdrop,1.0f);
            if(edgeDistance >= SHAPE_GLASS_EDGE_WIDTH) {
                window.Buffer[index] = center;
                continue;
            }

            const float edgeStrength = 1.0f - edgeDistance / SHAPE_GLASS_EDGE_WIDTH;
            const float reflectionStrength = 0.78f * edgeStrength * edgeStrength;
            const Vec2 reflectedPoint = Vec2_Sub(nearest,Vec2_Sub(point,nearest));
            const int sampleX = (int)F32_Clamp(
                floorf(reflectedPoint.x),(float)copyX0,(float)copyX1
            );
            const int sampleY = (int)F32_Clamp(
                floorf(reflectedPoint.y),(float)copyY0,(float)copyY1
            );
            unsigned int reflection = GlassBackdrop[(size_t)sampleY * screenWidth + (size_t)sampleX];
            reflection = Render2D_BlendPixel(reflectionTint,reflection,1.0f);
            unsigned int result = Shape_GlassMix(reflection,center,reflectionStrength);
            result = Shape_GlassMix(0xFFFFFFFFU,result,0.12f * edgeStrength * edgeStrength);
            window.Buffer[index] = result;
        }
    }
}
static void Shape_RenderSprite(Shape* s,Vec2 p,Vec2 d){
    if(!s->texture || !s->texture->img || !s->texture->w || !s->texture->h) return;
    const float x = F32_Min(p.x,p.x + d.x);
    const float y = F32_Min(p.y,p.y + d.y);
    const float w = F32_Abs(d.x);
    const float h = F32_Abs(d.y);
    const float ox = (float)s->texture->w * 0.25f;
    const float oy = (float)s->texture->h * 0.25f;
    const float sw = (float)s->texture->w * 0.5f;
    const float sh = (float)s->texture->h * 0.5f;
    const unsigned int variant = s->spriteMode % 12U;
    const unsigned int family = variant / 3U;
    unsigned int blend = variant % 3U;
    if(s->renderMode == SHAPE_RENDER_ALPHA || s->renderMode == SHAPE_RENDER_TEXTURE_ALPHA)
        blend = blend == 2U ? 2U : 1U;
    switch(family){
        case 0:
            if(blend == 0U) Sprite_Render(WINDOW_STD_ARGS,s->texture,x,y);
            else if(blend == 1U) Sprite_RenderAlpha(WINDOW_STD_ARGS,s->texture,x,y);
            else Sprite_RenderAlphaTint(WINDOW_STD_ARGS,s->texture,x,y,s->color);
            break;
        case 1:
            if(blend == 0U) Sprite_RenderResize(WINDOW_STD_ARGS,s->texture,x,y,w,h);
            else if(blend == 1U) Sprite_RenderResizeAlpha(WINDOW_STD_ARGS,s->texture,x,y,w,h);
            else Sprite_RenderResizeAlphaTint(WINDOW_STD_ARGS,s->texture,x,y,w,h,s->color);
            break;
        case 2:
            if(blend == 0U) Sprite_RenderSub(WINDOW_STD_ARGS,s->texture,x,y,ox,oy,sw,sh);
            else if(blend == 1U) Sprite_RenderSubAlpha(WINDOW_STD_ARGS,s->texture,x,y,ox,oy,sw,sh);
            else Sprite_RenderSubAlphaTint(WINDOW_STD_ARGS,s->texture,x,y,ox,oy,sw,sh,s->color);
            break;
        default:
            if(blend == 0U) Sprite_RenderSubResize(WINDOW_STD_ARGS,s->texture,x,y,w,h,ox,oy,sw,sh);
            else if(blend == 1U) Sprite_RenderSubResizeAlpha(WINDOW_STD_ARGS,s->texture,x,y,w,h,ox,oy,sw,sh);
            else Sprite_RenderSubResizeAlphaTint(WINDOW_STD_ARGS,s->texture,x,y,w,h,ox,oy,sw,sh,s->color);
            break;
    }
}
static void Shape_RenderLinePath(Shape* s){
    const char texture = s->useTexture ||
        s->renderMode == SHAPE_RENDER_TEXTURE ||
        s->renderMode == SHAPE_RENDER_TEXTURE_ALPHA;
    const char alpha = s->renderMode == SHAPE_RENDER_ALPHA ||
        s->renderMode == SHAPE_RENDER_TEXTURE_ALPHA ||
        s->renderMode == SHAPE_RENDER_GLASS;
    const char useTexture = texture && s->texture && s->texture->img;
    const char useAlpha = alpha && s->renderMode != SHAPE_RENDER_WIRE;
    const unsigned int color = useAlpha ? Shape_AlphaColor(s->color) : s->color;

    if(s->type == SHAPE_LINE){
        const Vec2 start = TransformedView_WorldScreenPos(&tv,s->Memory[0]);
        const Vec2 end = TransformedView_WorldScreenPos(&tv,s->Memory[1]);
        if(s->renderMode == SHAPE_RENDER_WIRE ||
           (s->renderMode == SHAPE_RENDER_FILL && !s->useTexture)){
            Line_RenderX(WINDOW_STD_ARGS,start,end,s->color,1.0f);
        }else if(useTexture && useAlpha){
            Line_RenderXTexAlpha(
                WINDOW_STD_ARGS,start,end,s->texture->img,
                (int)s->texture->w,(int)s->texture->h,color
            );
        }else if(useTexture){
            Line_RenderXTex(
                WINDOW_STD_ARGS,start,end,s->texture->img,
                (int)s->texture->w,(int)s->texture->h
            );
        }else if(useAlpha){
            Line_RenderXAlpha(WINDOW_STD_ARGS,start,end,color);
        }else{
            Line_RenderX(WINDOW_STD_ARGS,start,end,s->color,1.0f);
        }
        return;
    }

    Vec2 controlPoints[4];
    for(unsigned int i = 0U;i<s->points;i++)
        controlPoints[i] = TransformedView_WorldScreenPos(&tv,s->Memory[i]);
    if(s->type == SHAPE_BEZIER){
        BCurve curve = BCurve_New(controlPoints[0],controlPoints[1],controlPoints[2]);
        if(useTexture && useAlpha)
            BCurve_RenderTexAlpha(
                WINDOW_STD_ARGS,&curve,SHAPE_BOUNDARY_SAMPLES,s->texture->img,
                (int)s->texture->w,(int)s->texture->h,color
            );
        else if(useTexture)
            BCurve_RenderTex(
                WINDOW_STD_ARGS,&curve,SHAPE_BOUNDARY_SAMPLES,s->texture->img,
                (int)s->texture->w,(int)s->texture->h
            );
        else if(useAlpha)
            BCurve_RenderAlpha(WINDOW_STD_ARGS,&curve,SHAPE_BOUNDARY_SAMPLES,color);
        else
            BCurve_RenderPath(WINDOW_STD_ARGS,&curve,SHAPE_BOUNDARY_SAMPLES,s->color);
    }else if(s->type == SHAPE_CUBIC){
        CubicBezier curve = CubicBezier_New(
            controlPoints[0],controlPoints[1],controlPoints[2],controlPoints[3]
        );
        if(useTexture && useAlpha)
            CubicBezier_RenderTexAlpha(
                WINDOW_STD_ARGS,&curve,SHAPE_BOUNDARY_SAMPLES,s->texture->img,
                (int)s->texture->w,(int)s->texture->h,color
            );
        else if(useTexture)
            CubicBezier_RenderTex(
                WINDOW_STD_ARGS,&curve,SHAPE_BOUNDARY_SAMPLES,s->texture->img,
                (int)s->texture->w,(int)s->texture->h
            );
        else if(useAlpha)
            CubicBezier_RenderAlpha(WINDOW_STD_ARGS,&curve,SHAPE_BOUNDARY_SAMPLES,color);
        else
            CubicBezier_Render(WINDOW_STD_ARGS,&curve,SHAPE_BOUNDARY_SAMPLES,s->color);
    }else{
        if(useTexture && useAlpha)
            CRSpline_RenderSegmentTexAlpha(
                WINDOW_STD_ARGS,controlPoints[0],controlPoints[1],
                controlPoints[2],controlPoints[3],SHAPE_BOUNDARY_SAMPLES,
                s->texture->img,(int)s->texture->w,(int)s->texture->h,color
            );
        else if(useTexture)
            CRSpline_RenderSegmentTex(
                WINDOW_STD_ARGS,controlPoints[0],controlPoints[1],
                controlPoints[2],controlPoints[3],SHAPE_BOUNDARY_SAMPLES,
                s->texture->img,(int)s->texture->w,(int)s->texture->h
            );
        else if(useAlpha)
            CRSpline_RenderSegmentAlpha(
                WINDOW_STD_ARGS,controlPoints[0],controlPoints[1],
                controlPoints[2],controlPoints[3],SHAPE_BOUNDARY_SAMPLES,color
            );
        else
            CRSpline_RenderSegment(
                WINDOW_STD_ARGS,controlPoints[0],controlPoints[1],
                controlPoints[2],controlPoints[3],SHAPE_BOUNDARY_SAMPLES,s->color
            );
    }
}
static void Shape_RenderAlphaFill(Shape* s,const Shape2D* geometry,Vec2 screenLo,Vec2 screenSize){
    const unsigned int color = Shape_AlphaColor(s->color);
    switch(s->type){
        case SHAPE_RECT:
            Rect_RenderXAlpha(WINDOW_STD_ARGS,screenLo,screenSize,color);
            break;
        case SHAPE_CIRCLE:
        case SHAPE_ELLIPSE:
            Circle_R_RenderAlpha(
                WINDOW_STD_ARGS,geometry->points[0],
                Vec2_Sub(geometry->points[1],geometry->points[0]),color
            );
            break;
        case SHAPE_ROUNDED:
            Circle_C_RenderAlpha(
                WINDOW_STD_ARGS,geometry->points[0],
                Vec2_Sub(geometry->points[1],geometry->points[0]),
                (Vec2){ 0.24f,0.24f },color
            );
            break;
        case SHAPE_TRIANGLE:
            Triangle_RenderXAlpha(
                WINDOW_STD_ARGS,geometry->points[0],geometry->points[1],
                geometry->points[2],color
            );
            break;
        case SHAPE_POLYGON:
            Poly_RenderXAlpha(
                WINDOW_STD_ARGS,geometry->points,(int)geometry->count,color
            );
            break;
        default:
            break;
    }
}
static void Shape_RenderTextureFill(Shape* s,const Shape2D* geometry,Vec2 screenLo,Vec2 screenSize,char alpha){
    if(!s->texture || !s->texture->img || !s->texture->w || !s->texture->h)
        return;
    const unsigned int opacity = alpha ? Shape_AlphaColor(s->color) : 0xFFFFFFFFU;
    switch(s->type){
        case SHAPE_RECT:
            if(alpha)
                Rect_RenderXTexAlpha(
                    WINDOW_STD_ARGS,screenLo,screenSize,s->texture->img,
                    (int)s->texture->w,(int)s->texture->h,opacity
                );
            else
                Rect_RenderXTex(
                    WINDOW_STD_ARGS,screenLo,screenSize,s->texture->img,
                    (int)s->texture->w,(int)s->texture->h
                );
            break;
        case SHAPE_CIRCLE:
        case SHAPE_ELLIPSE:
            if(alpha)
                Circle_R_RenderTexAlpha(
                    WINDOW_STD_ARGS,geometry->points[0],
                    Vec2_Sub(geometry->points[1],geometry->points[0]),
                    s->texture->img,(int)s->texture->w,(int)s->texture->h,opacity
                );
            else
                Circle_R_RenderTex(
                    WINDOW_STD_ARGS,geometry->points[0],
                    Vec2_Sub(geometry->points[1],geometry->points[0]),
                    s->texture->img,(int)s->texture->w,(int)s->texture->h
                );
            break;
        case SHAPE_ROUNDED:
            if(alpha)
                Circle_C_RenderTexAlpha(
                    WINDOW_STD_ARGS,geometry->points[0],
                    Vec2_Sub(geometry->points[1],geometry->points[0]),
                    (Vec2){ 0.24f,0.24f },s->texture->img,
                    (int)s->texture->w,(int)s->texture->h,opacity
                );
            else
                Circle_C_RenderTex(
                    WINDOW_STD_ARGS,geometry->points[0],
                    Vec2_Sub(geometry->points[1],geometry->points[0]),
                    (Vec2){ 0.24f,0.24f },s->texture->img,
                    (int)s->texture->w,(int)s->texture->h
                );
            break;
        case SHAPE_TRIANGLE:
            if(alpha)
                Triangle_RenderXTexAlpha(
                    WINDOW_STD_ARGS,geometry->points[0],geometry->points[1],
                    geometry->points[2],s->texture->img,(int)s->texture->w,
                    (int)s->texture->h,opacity
                );
            else
                Triangle_RenderXTex(
                    WINDOW_STD_ARGS,geometry->points[0],geometry->points[1],
                    geometry->points[2],s->texture->img,(int)s->texture->w,
                    (int)s->texture->h
                );
            break;
        case SHAPE_POLYGON:
            if(alpha)
                Poly_RenderXTexAlpha(
                    WINDOW_STD_ARGS,geometry->points,(int)geometry->count,
                    s->texture->img,(int)s->texture->w,(int)s->texture->h,opacity
                );
            else
                Poly_RenderXTex(
                    WINDOW_STD_ARGS,geometry->points,(int)geometry->count,
                    s->texture->img,(int)s->texture->w,(int)s->texture->h
                );
            break;
        default:
            break;
    }
}
static void Shape_Render(Shape* s){
    Vec2 geometryPoints[SHAPE_BOUNDARY_SAMPLES + 1U];
    const Shape2D geometry = Shape_Geometry(
        s,geometryPoints,SHAPE_BOUNDARY_SAMPLES + 1U,1
    );
    Vec2 screenLo,screenHi;
    Shape2D_Bounds(&geometry,&screenLo,&screenHi);
    const Vec2 screenSize = { F32_Abs(screenHi.x - screenLo.x),F32_Abs(screenHi.y - screenLo.y) };
    const Vec2 center = TransformedView_WorldScreenPos(&tv,s->Memory[0]);
    const float circleRadiusWorld = s->type == SHAPE_CIRCLE
        ? Vec2_Mag(Vec2_Sub(s->Memory[1],s->Memory[0]))
        : 0.0f;
    const Vec2 radius = TransformedView_WorldScreenLength(&tv,(Vec2){ circleRadiusWorld,circleRadiusWorld });
    const char isCurve = s->type == SHAPE_BEZIER || s->type == SHAPE_CUBIC || s->type == SHAPE_SPLINE;

    if(s->type == SHAPE_POINT){
        const char texture = s->useTexture ||
            s->renderMode == SHAPE_RENDER_TEXTURE ||
            s->renderMode == SHAPE_RENDER_TEXTURE_ALPHA;
        const char alpha = s->renderMode == SHAPE_RENDER_ALPHA ||
            s->renderMode == SHAPE_RENDER_TEXTURE_ALPHA ||
            s->renderMode == SHAPE_RENDER_GLASS;
        if(texture && s->texture && alpha)
            Point_RenderXTexAlpha(
                WINDOW_STD_ARGS,center.x,center.y,s->texture->img,
                (int)s->texture->w,(int)s->texture->h,Shape_AlphaColor(s->color)
            );
        else if(texture && s->texture)
            Point_RenderXTex(
                WINDOW_STD_ARGS,center.x,center.y,s->texture->img,
                (int)s->texture->w,(int)s->texture->h
            );
        else if(alpha)
            Point_RenderXAlpha(WINDOW_STD_ARGS,center.x,center.y,Shape_AlphaColor(s->color));
        else
            Point_RenderX(WINDOW_STD_ARGS,center.x,center.y,s->color);
    }else if(s->type == SHAPE_LINE || isCurve){
        Shape_RenderLinePath(s);
    }else if(s->renderMode == SHAPE_RENDER_GLASS){
        Shape_RenderGlassFill(s,&geometry,screenLo,screenHi);
    }else if(s->type == SHAPE_SPRITE && s->renderMode != SHAPE_RENDER_WIRE){
        Shape_RenderSprite(s,screenLo,screenSize);
    }else if(s->renderMode == SHAPE_RENDER_WIRE){
        if(s->type == SHAPE_RECT || s->type == SHAPE_SPRITE){
            Rect_RenderXWire(WINDOW_STD_ARGS,
                (Vec2){ F32_Min(screenLo.x,screenHi.x),F32_Min(screenLo.y,screenHi.y) },
                screenSize,s->color,1.0f);
        }else if(s->type == SHAPE_CIRCLE){
            Circle_R_RenderWire(WINDOW_STD_ARGS,center,
                (Vec2){ F32_Abs(radius.x),F32_Abs(radius.y) },s->color,1.0f);
        }else if(s->type == SHAPE_ELLIPSE){
            Circle_R_RenderWire(WINDOW_STD_ARGS,center,Vec2_Mulf(screenSize,0.5f),s->color,1.0f);
        }else if(s->type == SHAPE_ROUNDED){
            Circle_C_RenderWire(WINDOW_STD_ARGS,
                Vec2_Mulf(Vec2_Add(screenLo,screenHi),0.5f),
                Vec2_Mulf(screenSize,0.5f),(Vec2){ 0.24f,0.24f },s->color,1.0f);
        }else if(s->type == SHAPE_TRIANGLE){
            Triangle_RenderXWire(WINDOW_STD_ARGS,
                TransformedView_WorldScreenPos(&tv,s->Memory[0]),
                TransformedView_WorldScreenPos(&tv,s->Memory[1]),
                TransformedView_WorldScreenPos(&tv,s->Memory[2]),s->color,1.0f);
        }else if(s->type == SHAPE_POLYGON && s->renderVariant == 0U){
            Poly_RenderXWire(WINDOW_STD_ARGS,s->Memory,(int)s->points,s->color,1.0f);
        }else{
            const unsigned int count = Shape2D_BoundaryCount(&geometry);
            for(unsigned int i = 0;i<count;i++){
                const unsigned int next = (i + 1U) % count;
                Line_RenderX(WINDOW_STD_ARGS,
                    Shape2D_BoundaryPoint(&geometry,i),
                    Shape2D_BoundaryPoint(&geometry,next),
                    s->color,1.0f);
            }
        }
    }else if(s->renderMode == SHAPE_RENDER_FILL && !s->useTexture){
        if(s->type == SHAPE_RECT){
            Rect_RenderX(WINDOW_STD_ARGS,
                (Vec2){ F32_Min(screenLo.x,screenHi.x),F32_Min(screenLo.y,screenHi.y) },
                screenSize,s->color);
        }else if(s->type == SHAPE_CIRCLE){
            Circle_R_Render(WINDOW_STD_ARGS,center,
                (Vec2){ F32_Abs(radius.x),F32_Abs(radius.y) },s->color);
        }else if(s->type == SHAPE_ELLIPSE){
            Circle_R_Render(WINDOW_STD_ARGS,center,Vec2_Mulf(screenSize,0.5f),s->color);
        }else if(s->type == SHAPE_ROUNDED){
            Circle_C_Render(WINDOW_STD_ARGS,
                Vec2_Mulf(Vec2_Add(screenLo,screenHi),0.5f),
                Vec2_Mulf(screenSize,0.5f),(Vec2){ 0.24f,0.24f },s->color);
        }else if(s->type == SHAPE_TRIANGLE){
            const Vec2 p1 = TransformedView_WorldScreenPos(&tv,s->Memory[0]);
            const Vec2 p2 = TransformedView_WorldScreenPos(&tv,s->Memory[1]);
            const Vec2 p3 = TransformedView_WorldScreenPos(&tv,s->Memory[2]);
            if(s->renderVariant == 0U)
                Triangle_RenderX(WINDOW_STD_ARGS,p1,p2,p3,s->color);
            else
                Triangle_Render(WINDOW_STD_ARGS,Triangle_New(p1,p2,p3),s->color);
        }else if(s->type == SHAPE_POLYGON){
            if(s->renderVariant == 0U)
                Poly_RenderX(WINDOW_STD_ARGS,s->Memory,(int)s->points,s->color);
            else
                Poly_RenderXScanline(WINDOW_STD_ARGS,s->Memory,(int)s->points,s->color);
        }
    }else if(s->renderMode == SHAPE_RENDER_ALPHA && !s->useTexture){
        Shape_RenderAlphaFill(s,&geometry,screenLo,screenSize);
    }else{
        const char texture = s->useTexture ||
            s->renderMode == SHAPE_RENDER_TEXTURE ||
            s->renderMode == SHAPE_RENDER_TEXTURE_ALPHA;
        const char alpha = s->renderMode == SHAPE_RENDER_TEXTURE_ALPHA ||
            s->renderMode == SHAPE_RENDER_ALPHA;
        if(texture) Shape_RenderTextureFill(s,&geometry,screenLo,screenSize,alpha);
    }

    if(s == SelectedShape){
        const Vec2 handleSize = TransformedView_WorldScreenLength(&tv,(Vec2){ 0.09f,0.09f });
        for(unsigned int i = 0;i<s->points;i++){
            const Vec2 p = TransformedView_WorldScreenPos(&tv,s->Memory[i]);
            Circle_R_RenderWire(WINDOW_STD_ARGS,p,
                (Vec2){ F32_Abs(handleSize.x),F32_Abs(handleSize.y) },RED,1.0f);
        }
    }
}
static const char* Shape_TypeName(unsigned int type){
    static const char* names[SHAPE_TYPE_COUNT] = {
        "Rect", "Line", "Circle", "Ellipse", "Rounded rect", "Bezier",
        "Cubic", "Catmull-Rom", "Triangle", "Polygon", "Sprite", "Point"
    };
    return names[type % SHAPE_TYPE_COUNT];
}
static const char* Shape_RenderName(unsigned int mode){
    static const char* names[SHAPE_RENDER_COUNT] = {
        "Wire", "Fill", "Alpha", "Texture", "Texture + alpha", "Glass"
    };
    return names[mode % SHAPE_RENDER_COUNT];
}
static void Shape_Free(Shape* s){
    free(s->Memory);
    s->Memory = NULL;
    s->points = 0;
}
static void Shape_Create(unsigned int type,Vec2 origin){
    Shape s = Shape_New(type,origin);
    if(!s.Memory) return;
    Vector_Push(&shapes,&s);
    if(SelectedShapeIndex >= 0)
        SelectedShape = (Shape*)Vector_Get(&shapes,(unsigned int)SelectedShapeIndex);
}

static void Setup(AlxWindow* w){
    ResizeAlxFont(32,32);

    tv = TransformedView_Make(
        (Vec2){ GetWidth(),GetHeight() },
        (Vec2){ 0.0f,0.0f },
        (Vec2){ 0.025f,0.025f },
        (float)GetWidth() / (float)GetHeight()
    );

    shapes = Vector_New(sizeof(Shape));
    CollisionPoints = Vector_New(sizeof(Vec2));
    DemoTexture = Sprite_New(64,64);
    DemoTextureAlt = Sprite_New(64,64);
    (void)Shape_EnsureGlassBackdrop();

    if(DemoTexture.img){
        for(unsigned int y = 0;y<DemoTexture.h;y++){
            for(unsigned int x = 0;x<DemoTexture.w;x++){
                const char checker = ((x / 8U) + (y / 8U)) % 2U;
                const unsigned int alpha = 0xFFU;
                const unsigned int red = checker ? 0xE8U : (unsigned int)(80U + x * 2U);
                const unsigned int green = checker ? 0xA6U : (unsigned int)(64U + y * 2U);
                const unsigned int blue = checker ? 0x4DU : (unsigned int)(160U + (x + y) % 80U);
                DemoTexture.img[y * DemoTexture.w + x] = (alpha << 24) | (red << 16) | (green << 8) | blue;
            }
        }
    }
    if(DemoTextureAlt.img){
        for(unsigned int y = 0;y<DemoTextureAlt.h;y++){
            for(unsigned int x = 0;x<DemoTextureAlt.w;x++){
                const char stripe = ((x + y) / 6U) % 2U;
                const unsigned int red = stripe ? 0x25U : (unsigned int)(40U + x * 2U);
                const unsigned int green = stripe ? 0xD6U : (unsigned int)(100U + y * 2U);
                const unsigned int blue = stripe ? 0xE8U : (unsigned int)(180U + (x + y) % 60U);
                DemoTextureAlt.img[y * DemoTextureAlt.w + x] = 0xFF000000U | (red << 16) | (green << 8) | blue;
            }
        }
    }
    CurrentTexture = &DemoTexture;
}
static void Shape_SelectAt(Vec2 mouse){
    SelectedShape = NULL;
    SelectedPoint = NULL;
    SelectedShapeIndex = -1;
    for(int i = (int)shapes.size - 1;i>=0;i--){
        Shape* s = (Shape*)Vector_Get(&shapes,(unsigned int)i);
        for(unsigned int j = 0;j<s->points;j++){
            if(Vec2_Mag2(Vec2_Sub(s->Memory[j],mouse)) <= SHAPE_PICK_RADIUS * SHAPE_PICK_RADIUS){
                SelectedShape = s;
                SelectedPoint = &s->Memory[j];
                SelectedShapeIndex = i;
                return;
            }
        }

        Vec2 geometryPoints[SHAPE_BOUNDARY_SAMPLES + 1U];
        const Shape2D geometry = Shape_Geometry(s,geometryPoints,SHAPE_BOUNDARY_SAMPLES + 1U,0);

        if(Shape2D_HitTest(&geometry,mouse,SHAPE_PICK_RADIUS)){
            SelectedShape = s;
            SelectedShapeIndex = i;
            return;
        }
    }
}
static void Shape_DeleteSelected(void){
    if(!SelectedShape) return;
    for(unsigned int i = 0;i<shapes.size;i++){
        Shape* s = (Shape*)Vector_Get(&shapes,i);
        if(s == SelectedShape){
            Shape_Free(s);
            Vector_Remove(&shapes,i);
            break;
        }
    }
    SelectedShape = NULL;
    SelectedPoint = NULL;
    SelectedShapeIndex = -1;
}
static void Shape_Update(AlxWindow* w){
    const Vec2 output = { (float)GetWidth(),(float)GetHeight() };
    TransformedView_Output(&tv,output);
    tv.AspectRatio = output.x / output.y;

    TransformedView_HandlePanZoom(&tv,w->Strokes,GetMouse());
    ScreenRect = TransformedView_ScreenWorldRect(&tv,(Rect){ 0.0f,0.0f,output.x,output.y });
    const Vec2 worldMouse = TransformedView_ScreenWorldPos(&tv,GetMouse());

    if(Stroke(ALX_MOUSE_L).PRESSED){
        Shape_SelectAt(worldMouse);
        DragBefore = worldMouse;
    }else if(Stroke(ALX_MOUSE_L).RELEASED){
        SelectedPoint = NULL;
    }else if(Stroke(ALX_MOUSE_L).DOWN && SelectedPoint){
        *SelectedPoint = worldMouse;
    }else if(Stroke(ALX_MOUSE_L).DOWN && SelectedShape){
        const Vec2 delta = Vec2_Sub(worldMouse,DragBefore);
        for(unsigned int i = 0;i<SelectedShape->points;i++)
            SelectedShape->Memory[i] = Vec2_Add(SelectedShape->Memory[i],delta);
        DragBefore = worldMouse;
    }

    if(Stroke(ALX_KEY_1).PRESSED) Shape_Create(SHAPE_RECT,worldMouse);
    if(Stroke(ALX_KEY_2).PRESSED) Shape_Create(SHAPE_LINE,worldMouse);
    if(Stroke(ALX_KEY_3).PRESSED) Shape_Create(SHAPE_CIRCLE,worldMouse);
    if(Stroke(ALX_KEY_4).PRESSED) Shape_Create(SHAPE_BEZIER,worldMouse);
    if(Stroke(ALX_KEY_5).PRESSED) Shape_Create(SHAPE_TRIANGLE,worldMouse);
    if(Stroke(ALX_KEY_6).PRESSED) Shape_Create(SHAPE_ELLIPSE,worldMouse);
    if(Stroke(ALX_KEY_7).PRESSED) Shape_Create(SHAPE_ROUNDED,worldMouse);
    if(Stroke(ALX_KEY_8).PRESSED) Shape_Create(SHAPE_POLYGON,worldMouse);
    if(Stroke(ALX_KEY_9).PRESSED) Shape_Create(SHAPE_SPRITE,worldMouse);
    if(Stroke(ALX_KEY_0).PRESSED) Shape_Create(SHAPE_POINT,worldMouse);
    if(Stroke(ALX_KEY_O).PRESSED) Shape_Create(SHAPE_CUBIC,worldMouse);
    if(Stroke(ALX_KEY_P).PRESSED) Shape_Create(SHAPE_SPLINE,worldMouse);

    if(Stroke(ALX_KEY_F).PRESSED){
        if(SelectedShape) SelectedShape->renderMode = (SelectedShape->renderMode + 1U) % SHAPE_RENDER_COUNT;
        else CurrentRenderMode = (CurrentRenderMode + 1U) % SHAPE_RENDER_COUNT;
    }
    if(Stroke(ALX_KEY_R).PRESSED){
        if(SelectedShape) SelectedShape->renderVariant = (SelectedShape->renderVariant + 1U) % SHAPE_RENDER_VARIANTS;
        else CurrentRenderVariant = (CurrentRenderVariant + 1U) % SHAPE_RENDER_VARIANTS;
    }
    if(Stroke(ALX_KEY_C).PRESSED){
        unsigned int* color = SelectedShape ? &SelectedShape->color : &CurrentColor;
        unsigned int index = 0;
        for(unsigned int i = 0;i<sizeof(ShapeColors) / sizeof(ShapeColors[0]);i++){
            if(ShapeColors[i] == *color){ index = i; break; }
        }
        *color = ShapeColors[(index + 1U) % (sizeof(ShapeColors) / sizeof(ShapeColors[0]))];
    }
    if(Stroke(ALX_KEY_T).PRESSED){
        if(SelectedShape) SelectedShape->useTexture = !SelectedShape->useTexture;
        else CurrentUseTexture = !CurrentUseTexture;
    }
    if(Stroke(ALX_KEY_Y).PRESSED){
        Sprite** texture = SelectedShape ? &SelectedShape->texture : &CurrentTexture;
        *texture = *texture == &DemoTexture ? &DemoTextureAlt : &DemoTexture;
    }
    if(Stroke(ALX_KEY_V).PRESSED){
        if(SelectedShape && SelectedShape->type == SHAPE_SPRITE)
            SelectedShape->spriteMode = (SelectedShape->spriteMode + 1U) % 12U;
        else
            CurrentSpriteMode = (CurrentSpriteMode + 1U) % 12U;
    }
    if(Stroke(ALX_KEY_REMOVE).PRESSED || Stroke(ALX_KEY_BACKSPACE).PRESSED)
        Shape_DeleteSelected();

    Clear(DARK_BLUE);
    for(unsigned int i = 0;i<shapes.size;i++){
        Shape* s = (Shape*)Vector_Get(&shapes,i);
        Vec2 geometryPointsA[SHAPE_BOUNDARY_SAMPLES + 1U];
        const Shape2D geometryA = Shape_Geometry(
            s,geometryPointsA,SHAPE_BOUNDARY_SAMPLES + 1U,0
        );
        Shape_Render(s);
        for(unsigned int j = i + 1U;j<shapes.size;j++){
            Shape* other = (Shape*)Vector_Get(&shapes,j);
            Vec2 geometryPointsB[SHAPE_BOUNDARY_SAMPLES + 1U];
            const Shape2D geometryB = Shape_Geometry(
                other,geometryPointsB,SHAPE_BOUNDARY_SAMPLES + 1U,0
            );
            if(!Shape2D_Intersections(&CollisionPoints,&geometryA,&geometryB)){
                printf("[Shape2D]: invalid intersection input or output vector\n");
                continue;
            }
            for(unsigned int k = 0;k<(unsigned int)CollisionPoints.size;k++){
                const Vec2 screen = TransformedView_WorldScreenPos(
                    &tv,*(Vec2*)Vector_Get(&CollisionPoints,k)
                );
                const Vec2 size = TransformedView_WorldScreenLength(&tv,(Vec2){ 0.10f,0.10f });
                Circle_R_Render(WINDOW_STD_ARGS,screen,
                    (Vec2){ F32_Abs(size.x),F32_Abs(size.y) },YELLOW);
            }
        }
    }

    char status[256];
    if(SelectedShape){
        snprintf(status,sizeof(status),"Selected: %s | %s | color C | texture T | sprite variant V",Shape_TypeName(SelectedShape->type),Shape_RenderName(SelectedShape->renderMode));
    }else{
        snprintf(status,sizeof(status),"New: %s | %s | texture %s",shapes.size ? "choose shape key" : "ready",Shape_RenderName(CurrentRenderMode),CurrentUseTexture ? "on" : "off");
    }

    RenderCStr(status,8,0 * GetAlxFont()->CharSizeY,WHITE);
    RenderCStr("1-R 2-L 3-C 4-B 5-T 6-E 7-RR 8-PG 9S- 0P O-C P-CR",8,1 * GetAlxFont()->CharSizeY,WHITE);
    RenderCStr("F Mode (includes Glass)  C Color  T Texture",8,2 * GetAlxFont()->CharSizeY,WHITE);
    RenderCStr("R-Triangle/Polygon  V-Sprite API  T-Texture fill",8,3 * GetAlxFont()->CharSizeY,WHITE);
    RenderCStr("Y-Texture source  |  BM-drag pan  |  Backspace-delete",8,4 * GetAlxFont()->CharSizeY,WHITE);
}
static void Delete(AlxWindow* w){
    for(unsigned int i = 0;i<shapes.size;i++)
        Shape_Free((Shape*)Vector_Get(&shapes,i));
    Vector_Free(&shapes);
    Vector_Free(&CollisionPoints);
    Sprite_Free(&DemoTexture);
    Sprite_Free(&DemoTextureAlt);
    free(GlassBackdrop);
    GlassBackdrop = NULL;
    GlassBackdropWidth = 0;
    GlassBackdropHeight = 0;
}

int main(){
    if(Create("Rendering and Shape Lab",1900,1000,1,1,Setup,Shape_Update,Delete))
        Start();
    return 0;
}
