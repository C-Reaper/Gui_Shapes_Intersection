#include "/home/codeleaded/System/Static/Library/WindowEngine.h"
#include "/home/codeleaded/System/Static/Library/Splines.h"
#include "/home/codeleaded/System/Static/Library/TransformedView.h"
#include "/home/codeleaded/System/Static/Library/Geometry.h"
#include "/home/codeleaded/System/Static/Library/Poly.h"
#include "/home/codeleaded/System/Static/Library/Sprite.h"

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
#define SHAPE_RENDER_COUNT          5

#define SHAPE_BOUNDARY_SAMPLES      64
#define SHAPE_PICK_RADIUS           0.18f
#define SHAPE_RENDER_VARIANTS       2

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
Sprite DemoTexture;
Sprite DemoTextureAlt;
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

static Vec2 Shape_PointAt(Shape* s,unsigned int index){
    return s->Memory[index % s->points];
}

static Vec2 Shape_CurvePoint(Shape* s,float t){
    if(s->type == SHAPE_BEZIER){
        BCurve curve = BCurve_New(s->Memory[0],s->Memory[1],s->Memory[2]);
        return BCurve_Point(&curve,t);
    }
    if(s->type == SHAPE_CUBIC){
        const float u = 1.0f - t;
        const float uu = u * u;
        const float tt = t * t;
        return (Vec2){
            uu * u * s->Memory[0].x + 3.0f * uu * t * s->Memory[1].x + 3.0f * u * tt * s->Memory[2].x + tt * t * s->Memory[3].x,
            uu * u * s->Memory[0].y + 3.0f * uu * t * s->Memory[1].y + 3.0f * u * tt * s->Memory[2].y + tt * t * s->Memory[3].y
        };
    }
    return CRSpline_Calc(s->Memory[0],s->Memory[1],s->Memory[2],s->Memory[3],t);
}

static char Shape_IsClosed(Shape* s){
    return s->type == SHAPE_RECT || s->type == SHAPE_CIRCLE ||
           s->type == SHAPE_ELLIPSE || s->type == SHAPE_ROUNDED ||
           s->type == SHAPE_TRIANGLE || s->type == SHAPE_POLYGON ||
           s->type == SHAPE_SPRITE;
}

static unsigned int Shape_BoundaryCount(Shape* s){
    if(s->type == SHAPE_POINT) return 1U;
    if(s->type == SHAPE_RECT || s->type == SHAPE_SPRITE) return 4U;
    if(s->type == SHAPE_CIRCLE || s->type == SHAPE_ELLIPSE || s->type == SHAPE_ROUNDED)
        return SHAPE_BOUNDARY_SAMPLES;
    if(s->type == SHAPE_BEZIER || s->type == SHAPE_CUBIC || s->type == SHAPE_SPLINE)
        return SHAPE_BOUNDARY_SAMPLES + 1U;
    return s->points;
}

static Vec2 Shape_BoundsMin(Shape* s){
    Vec2 p = s->Memory[0];
    if(s->type == SHAPE_CIRCLE || s->type == SHAPE_ELLIPSE || s->type == SHAPE_ROUNDED){
        const Vec2 r = Vec2_Sub(s->Memory[1],s->Memory[0]);
        p = (Vec2){ s->Memory[0].x - F32_Abs(r.x),s->Memory[0].y - F32_Abs(r.y) };
        if(s->type == SHAPE_CIRCLE){
            const float radius = Vec2_Mag(r);
            p = (Vec2){ s->Memory[0].x - radius,s->Memory[0].y - radius };
        }
        return p;
    }
    for(unsigned int i = 1;i<s->points;i++){
        p.x = F32_Min(p.x,s->Memory[i].x);
        p.y = F32_Min(p.y,s->Memory[i].y);
    }
    return p;
}

static Vec2 Shape_BoundsMax(Shape* s){
    Vec2 p = s->Memory[0];
    if(s->type == SHAPE_CIRCLE || s->type == SHAPE_ELLIPSE || s->type == SHAPE_ROUNDED){
        const Vec2 r = Vec2_Sub(s->Memory[1],s->Memory[0]);
        p = (Vec2){ s->Memory[0].x + F32_Abs(r.x),s->Memory[0].y + F32_Abs(r.y) };
        if(s->type == SHAPE_CIRCLE){
            const float radius = Vec2_Mag(r);
            p = (Vec2){ s->Memory[0].x + radius,s->Memory[0].y + radius };
        }
        return p;
    }
    for(unsigned int i = 1;i<s->points;i++){
        p.x = F32_Max(p.x,s->Memory[i].x);
        p.y = F32_Max(p.y,s->Memory[i].y);
    }
    return p;
}

static Vec2 Shape_BoundaryPoint(Shape* s,unsigned int index){
    if(s->type == SHAPE_CIRCLE || s->type == SHAPE_ELLIPSE){
        const Vec2 r = Vec2_Sub(s->Memory[1],s->Memory[0]);
        const float angle = F32_PI2 * (float)index / (float)SHAPE_BOUNDARY_SAMPLES;
        if(s->type == SHAPE_CIRCLE){
            const float radius = Vec2_Mag(r);
            return (Vec2){ s->Memory[0].x + cosf(angle) * radius,s->Memory[0].y + sinf(angle) * radius };
        }
        return (Vec2){ s->Memory[0].x + cosf(angle) * F32_Abs(r.x),s->Memory[0].y + sinf(angle) * F32_Abs(r.y) };
    }
    if(s->type == SHAPE_ROUNDED){
        const Vec2 lo = Shape_BoundsMin(s);
        const Vec2 hi = Shape_BoundsMax(s);
        const float radius = F32_Min(hi.x - lo.x,hi.y - lo.y) * 0.24f;
        const unsigned int cornerSamples = SHAPE_BOUNDARY_SAMPLES / 4U;
        const unsigned int corner = index / cornerSamples;
        const unsigned int local = index % cornerSamples;
        const float angle = -F32_PI05 + (F32_PI05 * (float)local / (float)(cornerSamples - 1U));
        Vec2 center;
        if(corner == 0U) center = (Vec2){ hi.x - radius,lo.y + radius };
        else if(corner == 1U) center = (Vec2){ hi.x - radius,hi.y - radius };
        else if(corner == 2U) center = (Vec2){ lo.x + radius,hi.y - radius };
        else center = (Vec2){ lo.x + radius,lo.y + radius };
        const float a = angle + (float)corner * F32_PI05;
        return (Vec2){ center.x + cosf(a) * radius,center.y + sinf(a) * radius };
    }
    if(s->type == SHAPE_BEZIER || s->type == SHAPE_CUBIC || s->type == SHAPE_SPLINE)
        return Shape_CurvePoint(s,(float)index / (float)SHAPE_BOUNDARY_SAMPLES);
    if(s->type == SHAPE_RECT || s->type == SHAPE_SPRITE){
        const Vec2 lo = Shape_BoundsMin(s);
        const Vec2 hi = Shape_BoundsMax(s);
        if(index == 0U) return lo;
        if(index == 1U) return (Vec2){ hi.x,lo.y };
        if(index == 2U) return hi;
        return (Vec2){ lo.x,hi.y };
    }
    return Shape_PointAt(s,index);
}

static char Shape_PointInPolygon(const Vec2* points,unsigned int count,Vec2 p){
    char inside = 0;
    for(unsigned int i = 0,j = count - 1U;i<count;j=i++){
        const Vec2 a = points[i];
        const Vec2 b = points[j];
        if(((a.y > p.y) != (b.y > p.y)) &&
           p.x < (b.x - a.x) * (p.y - a.y) / (b.y - a.y) + a.x)
            inside = !inside;
    }
    return inside;
}

static char Shape_PointInside(Shape* s,Vec2 p){
    if(!Shape_IsClosed(s)) return 0;
    if(s->type == SHAPE_CIRCLE){
        const float radius = Vec2_Mag(Vec2_Sub(s->Memory[1],s->Memory[0]));
        return Vec2_Mag2(Vec2_Sub(p,s->Memory[0])) <= radius * radius;
    }
    if(s->type == SHAPE_ELLIPSE){
        const Vec2 r = Vec2_Sub(s->Memory[1],s->Memory[0]);
        const float rx = F32_Abs(r.x);
        const float ry = F32_Abs(r.y);
        if(rx <= 0.0f || ry <= 0.0f) return 0;
        const float x = (p.x - s->Memory[0].x) / rx;
        const float y = (p.y - s->Memory[0].y) / ry;
        return x * x + y * y <= 1.0f;
    }
    if(s->type == SHAPE_RECT || s->type == SHAPE_SPRITE || s->type == SHAPE_ROUNDED){
        const Vec2 lo = Shape_BoundsMin(s);
        const Vec2 hi = Shape_BoundsMax(s);
        if(p.x < lo.x || p.x > hi.x || p.y < lo.y || p.y > hi.y) return 0;
        if(s->type != SHAPE_ROUNDED) return 1;
        const float radius = F32_Min(hi.x - lo.x,hi.y - lo.y) * 0.24f;
        const Vec2 center = {
            F32_Clamp(p.x,lo.x + radius,hi.x - radius),
            F32_Clamp(p.y,lo.y + radius,hi.y - radius)
        };
        return Vec2_Mag2(Vec2_Sub(p,center)) <= radius * radius;
    }
    const unsigned int count = Shape_BoundaryCount(s);
    if(count < 3U) return 0;
    Vec2 points[SHAPE_BOUNDARY_SAMPLES + 1U];
    for(unsigned int i = 0;i<count;i++) points[i] = Shape_BoundaryPoint(s,i);
    return Shape_PointInPolygon(points,count,p);
}

static float Shape_SegmentDistance2(Vec2 p,Vec2 a,Vec2 b){
    const Vec2 ab = Vec2_Sub(b,a);
    const float length2 = Vec2_Mag2(ab);
    const float t = length2 > 0.0f ? F32_Clamp(Vec2_Dot(Vec2_Sub(p,a),ab) / length2,0.0f,1.0f) : 0.0f;
    return Vec2_Mag2(Vec2_Sub(p,Vec2_Add(a,Vec2_Mulf(ab,t))));
}

static char Shape_HitTest(Shape* s,Vec2 p){
    if(Shape_PointInside(s,p)) return 1;
    const unsigned int count = Shape_BoundaryCount(s);
    if(count == 1U) return Vec2_Mag2(Vec2_Sub(p,s->Memory[0])) <= SHAPE_PICK_RADIUS * SHAPE_PICK_RADIUS;
    const unsigned int segments = Shape_IsClosed(s) ? count : count - 1U;
    for(unsigned int i = 0;i<segments;i++){
        const Vec2 a = Shape_BoundaryPoint(s,i);
        const Vec2 b = Shape_BoundaryPoint(s,(i + 1U) % count);
        if(Shape_SegmentDistance2(p,a,b) <= SHAPE_PICK_RADIUS * SHAPE_PICK_RADIUS)
            return 1;
    }
    return 0;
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

static void Shape_RenderScan(Shape* s,char texture,char alpha){
    const Vec2 lo = Shape_BoundsMin(s);
    const Vec2 hi = Shape_BoundsMax(s);
    const Vec2 a = TransformedView_WorldScreenPos(&tv,lo);
    const Vec2 b = TransformedView_WorldScreenPos(&tv,hi);
    if(!isfinite(a.x) || !isfinite(a.y) || !isfinite(b.x) || !isfinite(b.y) ||
       F32_Max(a.x,b.x) < 0.0f || F32_Max(a.y,b.y) < 0.0f ||
       F32_Min(a.x,b.x) >= (float)GetWidth() || F32_Min(a.y,b.y) >= (float)GetHeight())
        return;
    const int minX = (int)F32_Clamp(floorf(F32_Min(a.x,b.x)),0.0f,(float)GetWidth() - 1.0f);
    const int minY = (int)F32_Clamp(floorf(F32_Min(a.y,b.y)),0.0f,(float)GetHeight() - 1.0f);
    const int maxX = (int)F32_Clamp(ceilf(F32_Max(a.x,b.x)),0.0f,(float)GetWidth() - 1.0f);
    const int maxY = (int)F32_Clamp(ceilf(F32_Max(a.y,b.y)),0.0f,(float)GetHeight() - 1.0f);
    if(minX > maxX || minY > maxY) return;

    const float worldWidth = hi.x - lo.x;
    const float worldHeight = hi.y - lo.y;
    for(int y = minY;y <= maxY;y++){
        for(int x = minX;x <= maxX;x++){
            const Vec2 world = TransformedView_ScreenWorldPos(&tv,(Vec2){ (float)x + 0.5f,(float)y + 0.5f });
            if(!Shape_PointInside(s,world)) continue;
            unsigned int color = s->color;
            if(texture && s->texture && s->texture->img && s->texture->w && s->texture->h){
                const float u = worldWidth > 0.0f ? (world.x - lo.x) / worldWidth : 0.0f;
                const float v = worldHeight > 0.0f ? (world.y - lo.y) / worldHeight : 0.0f;
                const unsigned int tx = (unsigned int)(F32_Clamp(u,0.0f,0.99999f) * (float)(s->texture->w - 1U));
                const unsigned int ty = (unsigned int)(F32_Clamp(v,0.0f,0.99999f) * (float)(s->texture->h - 1U));
                color = s->texture->img[ty * s->texture->w + tx];
            }
            const int index = y * GetWidth() + x;
            if(alpha) Memset_Alpha(window.Buffer + index,Shape_AlphaColor(color),1U);
            else window.Buffer[index] = color;
        }
    }
}

static char Shape_ClipLine(Vec2* a,Vec2* b){
    if(!isfinite(a->x) || !isfinite(a->y) || !isfinite(b->x) || !isfinite(b->y))
        return 0;
    const float dx = b->x - a->x;
    const float dy = b->y - a->y;
    if(!isfinite(dx) || !isfinite(dy)) return 0;
    const float p[] = { -dx,dx,-dy,dy };
    const float q[] = { a->x,(float)(GetWidth() - 1) - a->x,a->y,(float)(GetHeight() - 1) - a->y };
    float enter = 0.0f;
    float leave = 1.0f;
    for(unsigned int i = 0;i<4U;i++){
        if(p[i] == 0.0f){
            if(q[i] < 0.0f) return 0;
            continue;
        }
        const float t = q[i] / p[i];
        if(p[i] < 0.0f) enter = F32_Max(enter,t);
        else leave = F32_Min(leave,t);
        if(enter > leave) return 0;
    }
    const Vec2 start = *a;
    *a = (Vec2){ start.x + dx * enter,start.y + dy * enter };
    *b = (Vec2){ start.x + dx * leave,start.y + dy * leave };
    return 1;
}

static void Shape_RenderLineMode(Shape* s,Vec2 a,Vec2 b,unsigned int step){
    if(s->renderMode == SHAPE_RENDER_WIRE || s->renderMode == SHAPE_RENDER_FILL){
        const Vec2 sa = TransformedView_WorldScreenPos(&tv,a);
        const Vec2 sb = TransformedView_WorldScreenPos(&tv,b);
        Line_RenderX(WINDOW_STD_ARGS,sa,sb,s->color,1.0f);
        return;
    }
    Vec2 sa = TransformedView_WorldScreenPos(&tv,a);
    Vec2 sb = TransformedView_WorldScreenPos(&tv,b);
    if(!Shape_ClipLine(&sa,&sb)) return;
    const float dx = sb.x - sa.x;
    const float dy = sb.y - sa.y;
    const int count = F32_Max(1.0f,ceilf(F32_Max(F32_Abs(dx),F32_Abs(dy))));
    for(int i = 0;i<=count;i++){
        const float t = (float)i / (float)count;
        const int x = (int)floorf(sa.x + dx * t);
        const int y = (int)floorf(sa.y + dy * t);
        if(x < 0 || x >= GetWidth() || y < 0 || y >= GetHeight()) continue;
        unsigned int color = s->color;
        if((s->renderMode == SHAPE_RENDER_TEXTURE || s->renderMode == SHAPE_RENDER_TEXTURE_ALPHA) &&
           s->texture && s->texture->img && s->texture->w && s->texture->h){
            const unsigned int tx = (unsigned int)(t * (float)(s->texture->w - 1U));
            const unsigned int ty = (step % s->texture->h);
            color = s->texture->img[ty * s->texture->w + tx];
        }
        const int index = y * GetWidth() + x;
        if(s->renderMode == SHAPE_RENDER_ALPHA || s->renderMode == SHAPE_RENDER_TEXTURE_ALPHA)
            Memset_Alpha(window.Buffer + index,Shape_AlphaColor(color),1U);
        else
            window.Buffer[index] = color;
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

static void Shape_Render(Shape* s){
    const Vec2 lo = Shape_BoundsMin(s);
    const Vec2 hi = Shape_BoundsMax(s);
    const Vec2 screenLo = TransformedView_WorldScreenPos(&tv,lo);
    const Vec2 screenHi = TransformedView_WorldScreenPos(&tv,hi);
    const Vec2 screenSize = { F32_Abs(screenHi.x - screenLo.x),F32_Abs(screenHi.y - screenLo.y) };
    const Vec2 center = TransformedView_WorldScreenPos(&tv,s->Memory[0]);
    const float circleRadiusWorld = s->type == SHAPE_CIRCLE
        ? Vec2_Mag(Vec2_Sub(s->Memory[1],s->Memory[0]))
        : 0.0f;
    const Vec2 radius = TransformedView_WorldScreenLength(&tv,(Vec2){ circleRadiusWorld,circleRadiusWorld });
    const char isCurve = s->type == SHAPE_BEZIER || s->type == SHAPE_CUBIC || s->type == SHAPE_SPLINE;

    if(s->type == SHAPE_POINT){
        if(s->renderMode == SHAPE_RENDER_ALPHA || s->renderMode == SHAPE_RENDER_TEXTURE_ALPHA)
            Point_RenderXAlpha(WINDOW_STD_ARGS,center.x,center.y,Shape_AlphaColor(s->color));
        else
            Point_RenderX(WINDOW_STD_ARGS,center.x,center.y,s->color);
    }else if(s->type == SHAPE_LINE || isCurve){
        const unsigned int count = s->type == SHAPE_LINE ? 1U : SHAPE_BOUNDARY_SAMPLES;
        Vec2 previous = s->type == SHAPE_LINE ? s->Memory[0] : Shape_CurvePoint(s,0.0f);
        for(unsigned int i = 1;i<=count;i++){
            const Vec2 next = s->type == SHAPE_LINE
                ? s->Memory[1]
                : Shape_CurvePoint(s,(float)i / (float)count);
            Shape_RenderLineMode(s,previous,next,i);
            previous = next;
        }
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
            const unsigned int count = Shape_BoundaryCount(s);
            for(unsigned int i = 0;i<count;i++){
                const unsigned int next = (i + 1U) % count;
                Line_RenderX(WINDOW_STD_ARGS,
                    TransformedView_WorldScreenPos(&tv,Shape_BoundaryPoint(s,i)),
                    TransformedView_WorldScreenPos(&tv,Shape_BoundaryPoint(s,next)),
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
        }else if(s->type == SHAPE_POLYGON && s->renderVariant == 0U){
            Poly_RenderX(WINDOW_STD_ARGS,s->Memory,(int)s->points,s->color);
        }else{
            Shape_RenderScan(s,0,0);
        }
    }else if(s->renderMode == SHAPE_RENDER_ALPHA && !s->useTexture){
        if(s->type == SHAPE_RECT){
            Rect_RenderXAlpha(WINDOW_STD_ARGS,
                (Vec2){ F32_Min(screenLo.x,screenHi.x),F32_Min(screenLo.y,screenHi.y) },
                screenSize,Shape_AlphaColor(s->color));
        }else{
            Shape_RenderScan(s,0,1);
        }
    }else{
        Shape_RenderScan(s,s->useTexture || s->renderMode == SHAPE_RENDER_TEXTURE || s->renderMode == SHAPE_RENDER_TEXTURE_ALPHA,s->renderMode == SHAPE_RENDER_TEXTURE_ALPHA || s->renderMode == SHAPE_RENDER_ALPHA);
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

static char Shape_AddUnique(Vector* points,Vec2 p){
    for(unsigned int i = 0;i<points->size;i++){
        const Vec2 existing = *(Vec2*)Vector_Get(points,i);
        if(Vec2_Mag2(Vec2_Sub(existing,p)) < 0.0001f)
            return 0;
    }
    Vector_Push(points,&p);
    return 1;
}

static char Shape_SegmentIntersect(Vec2 a,Vec2 b,Vec2 c,Vec2 d,Vec2* intersection){
    const Vec2 r = Vec2_Sub(b,a);
    const Vec2 q = Vec2_Sub(d,c);
    const float denominator = r.x * q.y - r.y * q.x;
    if(F32_Abs(denominator) < 0.000001f) return 0;
    const Vec2 offset = Vec2_Sub(c,a);
    const float t = (offset.x * q.y - offset.y * q.x) / denominator;
    const float u = (offset.x * r.y - offset.y * r.x) / denominator;
    if(t < 0.0f || t > 1.0f || u < 0.0f || u > 1.0f) return 0;
    *intersection = Vec2_Add(a,Vec2_Mulf(r,t));
    return 1;
}

static Vector Shape_Collision(Shape* a,Shape* b){
    Vector intersections = Vector_New(sizeof(Vec2));
    const Vec2 minA = Shape_BoundsMin(a);
    const Vec2 maxA = Shape_BoundsMax(a);
    const Vec2 minB = Shape_BoundsMin(b);
    const Vec2 maxB = Shape_BoundsMax(b);
    if(maxA.x < minB.x || maxB.x < minA.x || maxA.y < minB.y || maxB.y < minA.y)
        return intersections;
    const unsigned int countA = Shape_BoundaryCount(a);
    const unsigned int countB = Shape_BoundaryCount(b);
    const unsigned int segmentsA = countA > 1U ? (Shape_IsClosed(a) ? countA : countA - 1U) : 0U;
    const unsigned int segmentsB = countB > 1U ? (Shape_IsClosed(b) ? countB : countB - 1U) : 0U;

    for(unsigned int i = 0;i<segmentsA;i++){
        const Vec2 a0 = Shape_BoundaryPoint(a,i);
        const Vec2 a1 = Shape_BoundaryPoint(a,(i + 1U) % countA);
        for(unsigned int j = 0;j<segmentsB;j++){
            const Vec2 b0 = Shape_BoundaryPoint(b,j);
            const Vec2 b1 = Shape_BoundaryPoint(b,(j + 1U) % countB);
            Vec2 point;
            if(Shape_SegmentIntersect(a0,a1,b0,b1,&point))
                Shape_AddUnique(&intersections,point);
        }
    }

    if(countA == 1U && segmentsB){
        const Vec2 point = a->Memory[0];
        for(unsigned int j = 0;j<segmentsB;j++){
            if(Shape_SegmentDistance2(point,Shape_BoundaryPoint(b,j),
               Shape_BoundaryPoint(b,(j + 1U) % countB)) < 0.0001f)
                Shape_AddUnique(&intersections,point);
        }
    }
    if(countB == 1U && segmentsA){
        const Vec2 point = b->Memory[0];
        for(unsigned int i = 0;i<segmentsA;i++){
            if(Shape_SegmentDistance2(point,Shape_BoundaryPoint(a,i),
               Shape_BoundaryPoint(a,(i + 1U) % countA)) < 0.0001f)
                Shape_AddUnique(&intersections,point);
        }
    }
    if(countA == 1U && countB == 1U &&
       Vec2_Mag2(Vec2_Sub(a->Memory[0],b->Memory[0])) < 0.0001f)
        Shape_AddUnique(&intersections,a->Memory[0]);

    if(intersections.size == 0U){
        if(Shape_IsClosed(b)){
            for(unsigned int i = 0;i<countA;i++){
                const Vec2 point = Shape_BoundaryPoint(a,i);
                if(Shape_PointInside(b,point)){
                    Shape_AddUnique(&intersections,point);
                    break;
                }
            }
        }
        if(intersections.size == 0U && Shape_IsClosed(a)){
            for(unsigned int i = 0;i<countB;i++){
                const Vec2 point = Shape_BoundaryPoint(b,i);
                if(Shape_PointInside(a,point)){
                    Shape_AddUnique(&intersections,point);
                    break;
                }
            }
        }
    }
    return intersections;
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
        "Wire", "Fill", "Alpha", "Texture", "Texture + alpha"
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
    DemoTexture = Sprite_New(64,64);
    DemoTextureAlt = Sprite_New(64,64);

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
        if(Shape_HitTest(s,mouse)){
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
        Shape_Render(s);
        for(unsigned int j = i + 1U;j<shapes.size;j++){
            Shape* other = (Shape*)Vector_Get(&shapes,j);
            Vector intersections = Shape_Collision(s,other);
            for(unsigned int k = 0;k<intersections.size;k++){
                const Vec2 screen = TransformedView_WorldScreenPos(&tv,*(Vec2*)Vector_Get(&intersections,k));
                const Vec2 size = TransformedView_WorldScreenLength(&tv,(Vec2){ 0.10f,0.10f });
                Circle_R_Render(WINDOW_STD_ARGS,screen,
                    (Vec2){ F32_Abs(size.x),F32_Abs(size.y) },YELLOW);
            }
            Vector_Free(&intersections);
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
    RenderCStr("F Mode  C Color  T Texture",8,2 * GetAlxFont()->CharSizeY,WHITE);
    RenderCStr("R-Triangle/Polygon  V-Sprite API  T-Texture fill",8,3 * GetAlxFont()->CharSizeY,WHITE);
    RenderCStr("Y-Texture source  |  BM-drag pan  |  Backspace-delete",8,4 * GetAlxFont()->CharSizeY,WHITE);
}

static void Delete(AlxWindow* w){
    for(unsigned int i = 0;i<shapes.size;i++)
        Shape_Free((Shape*)Vector_Get(&shapes,i));
    Vector_Free(&shapes);
    Sprite_Free(&DemoTexture);
    Sprite_Free(&DemoTextureAlt);
}

int main(){
    if(Create("Rendering and Shape Lab",1900,1000,1,1,Setup,Shape_Update,Delete))
        Start();
    return 0;
}
