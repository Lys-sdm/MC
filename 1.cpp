// VoxelCraft Survival Plus - 无限世界 / 方块纹理 / 动物 / 三阶全套装备
// 编译 (MSYS2 MINGW64):
//   g++ -O2 -std=c++17 1.cpp glad.c -Iinclude -Llib-mingw-w64 -lglfw3 -lopengl32 -lgdi32 -o 1.exe

#include <glad/glad.h>
#include <GLFW/glfw3.h>
#include <cstdio>
#include <cstdint>
#include <cmath>
#include <cstring>
#include <cstdlib>
#include <vector>
#include <string>
#include <utility>
#include <algorithm>
#include <initializer_list>
#include <unordered_map>

// ============================================================
//  数学
// ============================================================
struct Vec3 { float x, y, z; };
inline Vec3 operator+(Vec3 a, Vec3 b){return {a.x+b.x,a.y+b.y,a.z+b.z};}
inline Vec3 operator-(Vec3 a, Vec3 b){return {a.x-b.x,a.y-b.y,a.z-b.z};}
inline Vec3 operator*(Vec3 a, float s){return {a.x*s,a.y*s,a.z*s};}
inline float dot(Vec3 a, Vec3 b){return a.x*b.x+a.y*b.y+a.z*b.z;}
inline Vec3 cross(Vec3 a, Vec3 b){return {a.y*b.z-a.z*b.y,a.z*b.x-a.x*b.z,a.x*b.y-a.y*b.x};}
inline Vec3 norm(Vec3 a){float l=sqrtf(dot(a,a));return l>1e-6f?a*(1.0f/l):Vec3{0,0,0};}

struct Mat4 {
    float m[16];
    static Mat4 id(){Mat4 r;memset(r.m,0,sizeof(r.m));r.m[0]=r.m[5]=r.m[10]=r.m[15]=1;return r;}
    static Mat4 persp(float fovy,float asp,float zn,float zf){
        Mat4 r;memset(r.m,0,sizeof(r.m));
        float t=1.0f/tanf(fovy*0.5f);
        r.m[0]=t/asp;r.m[5]=t;r.m[10]=(zf+zn)/(zn-zf);r.m[11]=-1;r.m[14]=2*zf*zn/(zn-zf);
        return r;
    }
    static Mat4 lookAt(Vec3 e,Vec3 c,Vec3 up){
        Vec3 f=norm(c-e),s=norm(cross(f,up)),u=cross(s,f);
        Mat4 r=id();
        r.m[0]=s.x;r.m[4]=s.y;r.m[8]=s.z;
        r.m[1]=u.x;r.m[5]=u.y;r.m[9]=u.z;
        r.m[2]=-f.x;r.m[6]=-f.y;r.m[10]=-f.z;
        r.m[12]=-dot(s,e);r.m[13]=-dot(u,e);r.m[14]=dot(f,e);
        return r;
    }
    static Mat4 trans(float x,float y,float z){Mat4 r=id();r.m[12]=x;r.m[13]=y;r.m[14]=z;return r;}
    static Mat4 scal(float x,float y,float z){Mat4 r=id();r.m[0]=x;r.m[5]=y;r.m[10]=z;return r;}
    static Mat4 rotY(float a){
        Mat4 r=id(); float c=cosf(a), s=sinf(a);
        r.m[0]=c; r.m[2]=-s; r.m[8]=s; r.m[10]=c;
        return r;
    }
    static Mat4 ortho(float l,float rr,float b,float t,float n,float f){
        Mat4 o=id();
        o.m[0]=2/(rr-l);o.m[5]=2/(t-b);o.m[10]=-2/(f-n);
        o.m[12]=-(rr+l)/(rr-l);o.m[13]=-(t+b)/(t-b);o.m[14]=-(f+n)/(f-n);
        return o;
    }
    Mat4 operator*(const Mat4& o) const {
        Mat4 r;
        for(int c=0;c<4;c++)for(int rr=0;rr<4;rr++){
            float s=0;for(int k=0;k<4;k++)s+=m[k*4+rr]*o.m[c*4+k];
            r.m[c*4+rr]=s;
        }
        return r;
    }
};

inline int cl255(int v){ return v<0?0:(v>255?255:v); }

// ============================================================
//  方块 / 纹理图集
// ============================================================
enum TileID {
    T_WHITE=0, T_GRASS_TOP, T_GRASS_SIDE, T_DIRT, T_STONE,
    T_LOG_SIDE, T_LOG_TOP, T_LEAVES, T_SAND, T_PLANK,
    T_TABLE_TOP, T_TABLE_SIDE, T_IRON_ORE, T_FARMLAND, NUM_TILES
};

enum BlockID {
    B_AIR=0, B_GRASS=1, B_DIRT=2, B_STONE=3, B_LOG=4,
    B_LEAVES=5, B_SAND=6, B_PLANK=7, B_TABLE=8,
    B_IRON_ORE=9, B_FARMLAND=10, NUM_BLOCKS=11
};

// 面顺序: +X -X +Y -Y +Z -Z
struct BlockDef { const char* name; uint8_t tile[6]; };
const BlockDef BLOCKS[NUM_BLOCKS] = {
    {"Air",       {0,0,0,0,0,0}},
    {"Grass",     {T_GRASS_SIDE,T_GRASS_SIDE,T_GRASS_TOP,T_DIRT,T_GRASS_SIDE,T_GRASS_SIDE}},
    {"Dirt",      {T_DIRT,T_DIRT,T_DIRT,T_DIRT,T_DIRT,T_DIRT}},
    {"Stone",     {T_STONE,T_STONE,T_STONE,T_STONE,T_STONE,T_STONE}},
    {"Wood Log",  {T_LOG_SIDE,T_LOG_SIDE,T_LOG_TOP,T_LOG_TOP,T_LOG_SIDE,T_LOG_SIDE}},
    {"Leaves",    {T_LEAVES,T_LEAVES,T_LEAVES,T_LEAVES,T_LEAVES,T_LEAVES}},
    {"Sand",      {T_SAND,T_SAND,T_SAND,T_SAND,T_SAND,T_SAND}},
    {"Plank",     {T_PLANK,T_PLANK,T_PLANK,T_PLANK,T_PLANK,T_PLANK}},
    {"Table",     {T_TABLE_SIDE,T_TABLE_SIDE,T_TABLE_TOP,T_PLANK,T_TABLE_SIDE,T_TABLE_SIDE}},
    {"Iron Ore",  {T_IRON_ORE,T_IRON_ORE,T_IRON_ORE,T_IRON_ORE,T_IRON_ORE,T_IRON_ORE}},
    {"Farmland",  {T_DIRT,T_DIRT,T_FARMLAND,T_DIRT,T_DIRT,T_DIRT}},
};

const int ATLAS_TILES = 8, TILE_PX = 16, ATLAS_PX = ATLAS_TILES*TILE_PX;
std::vector<uint8_t> g_atlas(ATLAS_PX*ATLAS_PX*4, 255);

inline uint32_t hash2i(int x,int y){
    uint32_t h=(uint32_t)x*374761343u + (uint32_t)y*668265263u;
    h ^= h>>13; h *= 1274126177u; h ^= h>>16;
    return h;
}
inline uint32_t hash3i(int x,int y,int z){ return hash2i(hash2i(x,y)^(uint32_t)z*2246822519u, z); }
inline int noise(int x,int y,int s){ return (int)(hash3i(x,y,s)&15)-8; }

inline void atlasPixel(int tile,int x,int y,int r,int g,int b){
    int ox=(tile%ATLAS_TILES)*TILE_PX, oy=(tile/ATLAS_TILES)*TILE_PX;
    uint8_t* p=&g_atlas[((oy+y)*ATLAS_PX + ox+x)*4];
    p[0]=(uint8_t)cl255(r); p[1]=(uint8_t)cl255(g); p[2]=(uint8_t)cl255(b); p[3]=255;
}

void buildAtlasData(){
    for(int t=0;t<NUM_TILES;t++)
    for(int y=0;y<TILE_PX;y++)
    for(int x=0;x<TILE_PX;x++){
        int n=noise(x,y,t+1), r=0,g=0,b=0;
        switch(t){
        case T_WHITE: r=g=b=255; break;
        case T_GRASS_TOP:  r=88+n*2; g=148+n*2; b=64+n; break;
        case T_GRASS_SIDE: {
            int edge = 12 + (int)(hash2i(x,17)%3);
            if(y>=edge){ r=88+n*2; g=148+n*2; b=64+n; }
            else       { r=132+n;  g=94+n;    b=66+n; }
            break;
        }
        case T_DIRT: r=132+n*2; g=96+n; b=68+n; break;
        case T_STONE: r=128+n*2; g=128+n*2; b=130+n*2; break;
        case T_LOG_SIDE: {
            int stripe = (x%5==0)?-30:((x%5==1)?-14:0);
            r=116+n+stripe; g=82+n+stripe; b=46+n+stripe; break;
        }
        case T_LOG_TOP: {
            float dx=x-7.5f, dy=y-7.5f;
            float d=sqrtf(dx*dx+dy*dy);
            int ring=((int)d)%3;
            r=150+n-ring*18; g=112+n-ring*14; b=66+n-ring*8; break;
        }
        case T_LEAVES:
            if((hash3i(x,y,77)&15)<3){ r=32+n; g=82+n; b=38+n; }
            else { r=62+n*2; g=132+n*2; b=60+n; }
            break;
        case T_SAND: r=220+n; g=208+n; b=164+n; break;
        case T_PLANK:
            r=190+n; g=152+n; b=98+n;
            if(y%5==0 || x==7){ r-=26; g-=24; b-=18; }
            break;
        case T_TABLE_TOP:
            r=170+n; g=124+n; b=70+n;
            if(y%4==0 || x%8==0){ r-=34; g-=28; b-=20; }
            break;
        case T_TABLE_SIDE:
            r=154+n; g=108+n; b=60+n;
            if(y%6==0){ r-=30; g-=24; b-=16; }
            break;
        case T_IRON_ORE:
            if((hash3i(x,y,91)%100)<11){ r=214+n; g=160+n; b=112+n; }
            else { r=124+n*2; g=124+n*2; b=126+n*2; }
            break;
        case T_FARMLAND:
            r=104+n*2; g=74+n; b=50+n;
            if(y>=13 && x%4<2){ r-=18; g-=14; b-=10; }
            break;
        }
        atlasPixel(t,x,y,r,g,b);
    }
}

GLuint g_texAtlas=0;
void uploadAtlas(){
    buildAtlasData();
    glGenTextures(1,&g_texAtlas);
    glBindTexture(GL_TEXTURE_2D,g_texAtlas);
    glTexImage2D(GL_TEXTURE_2D,0,GL_RGBA,ATLAS_PX,ATLAS_PX,0,GL_RGBA,GL_UNSIGNED_BYTE,g_atlas.data());
    glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_MIN_FILTER,GL_NEAREST);
    glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_MAG_FILTER,GL_NEAREST);
    glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_WRAP_S,GL_CLAMP_TO_EDGE);
    glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_WRAP_T,GL_CLAMP_TO_EDGE);
}

// ============================================================
//  无限区块世界
// ============================================================
const int CS = 16;       // 区块宽
const int WY = 64;       // 世界高度
const int VIEW_CHUNKS = 4;

inline int floorDiv(int v,int d){ return v>=0 ? v/d : -((-v+d-1)/d); }
inline uint64_t chunkKey(int cx,int cz){ return ((uint64_t)(uint32_t)cx<<32) | (uint32_t)cz; }
inline int cidx(int lx,int y,int lz){ return (y*CS+lz)*CS+lx; }

struct Chunk {
    int cx=0, cz=0;
    bool generated=false, dirty=true;
    uint8_t data[CS*WY*CS];
    GLuint vao=0, vbo=0, ebo=0;
    size_t idxCount=0;
};
std::unordered_map<uint64_t, Chunk*> chunks;

Chunk* rawChunk(int cx,int cz){
    uint64_t k=chunkKey(cx,cz);
    auto it=chunks.find(k);
    if(it!=chunks.end()) return it->second;
    Chunk* c=new Chunk();
    c->cx=cx; c->cz=cz;
    memset(c->data,0,sizeof(c->data));
    chunks[k]=c;
    return c;
}
Chunk* findChunk(int cx,int cz){
    auto it=chunks.find(chunkKey(cx,cz));
    return it==chunks.end()?nullptr:it->second;
}

inline float heightAt(int x,int z){
    float fx=(float)x, fz=(float)z;
    float h=17.0f;
    h += 5.0f*sinf(fx*0.075f)*cosf(fz*0.083f);
    h += 3.0f*sinf((fx+fz)*0.17f+0.7f);
    h += 2.0f*cosf(fx*0.31f-fz*0.27f);
    if(h<4.0f) h=4.0f;
    if(h>WY-14) h=WY-14;
    return h;
}

void generateChunk(Chunk* c){
    int bx=c->cx*CS, bz=c->cz*CS;
    for(int lz=0;lz<CS;lz++)
    for(int lx=0;lx<CS;lx++){
        int gx=bx+lx, gz=bz+lz;
        int h=(int)floorf(heightAt(gx,gz));
        for(int y=0;y<=h;y++){
            uint8_t b;
            if(y==h) b=B_GRASS;
            else if(y>=h-3) b=B_DIRT;
            else if(y>2 && (hash3i(gx,y,gz)%100)<3) b=B_IRON_ORE;
            else b=B_STONE;
            c->data[cidx(lx,y,lz)]=b;
        }
    }
    // 树：只写入本区块范围，用候选点周围 2 格保证跨区块连续
    for(int tx=bx-2; tx<bx+CS+2; tx++)
    for(int tz=bz-2; tz<bz+CS+2; tz++){
        if((hash2i(tx,tz)&0xFF)>=6) continue;
        int gy=(int)floorf(heightAt(tx,tz));
        uint32_t hsh=hash2i(tx+991,tz+17);
        int trunkH=3+(int)(hsh%3);
        auto put=[&](int x,int y,int z,uint8_t b){
            if(x<bx||x>=bx+CS||z<bz||z>=bz+CS||y<0||y>=WY) return;
            uint8_t& cell=c->data[cidx(x-bx,y,z-bz)];
            if(cell==0) cell=b;
        };
        for(int k=1;k<=trunkH;k++) put(tx,gy+k,tz,B_LOG);
        int topY=gy+trunkH;
        for(int dx=-2;dx<=2;dx++)
        for(int dz=-2;dz<=2;dz++)
        for(int dy=-1;dy<=2;dy++){
            if(dx*dx+dz*dz+dy*dy>6) continue;
            if(dx==0&&dz==0&&dy>=0) continue;
            put(tx+dx,topY+dy,tz+dz,B_LEAVES);
        }
    }
}

Chunk* ensureChunk(int cx,int cz){
    Chunk* c=rawChunk(cx,cz);
    if(!c->generated){ c->generated=true; generateChunk(c); }
    return c;
}

inline uint8_t getB(int x,int y,int z){
    if(y<0||y>=WY) return 0;
    Chunk* c=ensureChunk(floorDiv(x,CS),floorDiv(z,CS));
    return c->data[cidx(x-c->cx*CS,y,z-c->cz*CS)];
}

inline void setB(int x,int y,int z,uint8_t b){
    if(y<0||y>=WY) return;
    int cx=floorDiv(x,CS), cz=floorDiv(z,CS);
    Chunk* c=ensureChunk(cx,cz);
    c->data[cidx(x-c->cx*CS,y,z-c->cz*CS)]=b;
    c->dirty=true;
    for(int dx=-1;dx<=1;dx++) for(int dz=-1;dz<=1;dz++){
        Chunk* n=findChunk(cx+dx,cz+dz);
        if(n) n->dirty=true;
    }
}

inline int findGround(int x,int z){
    for(int y=WY-1;y>=0;y--) if(getB(x,y,z)!=B_AIR) return y;
    return -1;
}

// ============================================================
//  物品 / 装备
// ============================================================
enum ToolKind { TK_NONE=0, TK_PICK=1, TK_SWORD=2, TK_AXE=3, TK_SHOVEL=4, TK_HOE=5, TK_ARMOR=6 };
enum ItemID {
    I_EMPTY=0,
    I_GRASS, I_DIRT, I_STONE, I_LOG, I_LEAVES, I_SAND, I_PLANK, I_STICK, I_APPLE, I_TABLE,
    I_WOOD_PICK, I_WOOD_SWORD, I_WOOD_AXE, I_WOOD_SHOVEL, I_WOOD_HOE,
    I_STONE_PICK, I_STONE_SWORD, I_STONE_AXE, I_STONE_SHOVEL, I_STONE_HOE,
    I_IRON_ORE, I_IRON_INGOT,
    I_IRON_PICK, I_IRON_SWORD, I_IRON_AXE, I_IRON_SHOVEL, I_IRON_HOE,
    I_WOOD_HELMET, I_WOOD_CHEST, I_WOOD_LEGS, I_WOOD_BOOTS,
    I_STONE_HELMET, I_STONE_CHEST, I_STONE_LEGS, I_STONE_BOOTS,
    I_IRON_HELMET, I_IRON_CHEST, I_IRON_LEGS, I_IRON_BOOTS,
    I_BEEF, I_PORK, I_MUTTON, I_CHICKEN_MEAT, I_LEATHER, I_WOOL, I_FEATHER,
    NUM_ITEMS
};

struct ItemDef {
    const char* name;
    float r,g,b;
    int blockID, stackMax, kind, tier; // tier: 0=木 1=石 2=铁
};
const ItemDef ITEMS[NUM_ITEMS] = {
    {"Empty",          0,0,0,            -1, 0, TK_NONE,  -1},
    {"Grass",          0.40f,0.68f,0.32f, 1,64, TK_NONE,  -1},
    {"Dirt",           0.53f,0.38f,0.26f, 2,64, TK_NONE,  -1},
    {"Stone",          0.52f,0.53f,0.54f, 3,64, TK_NONE,  -1},
    {"Wood Log",       0.55f,0.40f,0.22f, 4,64, TK_NONE,  -1},
    {"Leaves",         0.24f,0.52f,0.23f, 5,64, TK_NONE,  -1},
    {"Sand",           0.86f,0.82f,0.59f, 6,64, TK_NONE,  -1},
    {"Plank",          0.75f,0.60f,0.39f, 7,64, TK_NONE,  -1},
    {"Stick",          0.55f,0.42f,0.20f,-1,64, TK_NONE,  -1},
    {"Apple",          0.85f,0.20f,0.20f,-1,64, TK_NONE,  -1},
    {"Crafting Table", 0.62f,0.42f,0.22f, 8,64, TK_NONE,  -1},
    {"Wood Pickaxe",   0.66f,0.47f,0.27f,-1, 1, TK_PICK,   0},
    {"Wood Sword",     0.70f,0.50f,0.29f,-1, 1, TK_SWORD,  0},
    {"Wood Axe",       0.64f,0.44f,0.24f,-1, 1, TK_AXE,    0},
    {"Wood Shovel",    0.68f,0.50f,0.30f,-1, 1, TK_SHOVEL, 0},
    {"Wood Hoe",       0.72f,0.54f,0.32f,-1, 1, TK_HOE,    0},
    {"Stone Pickaxe",  0.54f,0.56f,0.58f,-1, 1, TK_PICK,   1},
    {"Stone Sword",    0.58f,0.60f,0.62f,-1, 1, TK_SWORD,  1},
    {"Stone Axe",      0.52f,0.54f,0.56f,-1, 1, TK_AXE,    1},
    {"Stone Shovel",   0.56f,0.58f,0.60f,-1, 1, TK_SHOVEL, 1},
    {"Stone Hoe",      0.60f,0.62f,0.64f,-1, 1, TK_HOE,    1},
    {"Iron Ore",       0.78f,0.60f,0.42f, 9,64, TK_NONE,  -1},
    {"Iron Ingot",     0.82f,0.84f,0.86f,-1,64, TK_NONE,  -1},
    {"Iron Pickaxe",   0.80f,0.82f,0.85f,-1, 1, TK_PICK,   2},
    {"Iron Sword",     0.86f,0.88f,0.92f,-1, 1, TK_SWORD,  2},
    {"Iron Axe",       0.76f,0.79f,0.83f,-1, 1, TK_AXE,    2},
    {"Iron Shovel",    0.83f,0.85f,0.88f,-1, 1, TK_SHOVEL, 2},
    {"Iron Hoe",       0.85f,0.87f,0.90f,-1, 1, TK_HOE,    2},
    {"Wood Helmet",    0.62f,0.44f,0.25f,-1, 1, TK_ARMOR,  0},
    {"Wood Chestplate",0.64f,0.46f,0.26f,-1, 1, TK_ARMOR,  0},
    {"Wood Leggings",  0.60f,0.42f,0.23f,-1, 1, TK_ARMOR,  0},
    {"Wood Boots",     0.58f,0.40f,0.21f,-1, 1, TK_ARMOR,  0},
    {"Stone Helmet",   0.50f,0.52f,0.54f,-1, 1, TK_ARMOR,  1},
    {"Stone Chestplate",0.53f,0.55f,0.57f,-1,1, TK_ARMOR,  1},
    {"Stone Leggings", 0.48f,0.50f,0.52f,-1, 1, TK_ARMOR,  1},
    {"Stone Boots",    0.46f,0.48f,0.50f,-1, 1, TK_ARMOR,  1},
    {"Iron Helmet",    0.78f,0.80f,0.83f,-1, 1, TK_ARMOR,  2},
    {"Iron Chestplate",0.82f,0.84f,0.87f,-1, 1, TK_ARMOR,  2},
    {"Iron Leggings",  0.76f,0.78f,0.81f,-1, 1, TK_ARMOR,  2},
    {"Iron Boots",     0.72f,0.75f,0.78f,-1, 1, TK_ARMOR,  2},
    {"Raw Beef",       0.70f,0.25f,0.25f,-1,64, TK_NONE,  -1},
    {"Raw Pork",       0.84f,0.52f,0.52f,-1,64, TK_NONE,  -1},
    {"Raw Mutton",     0.72f,0.38f,0.38f,-1,64, TK_NONE,  -1},
    {"Raw Chicken",    0.86f,0.72f,0.52f,-1,64, TK_NONE,  -1},
    {"Leather",        0.58f,0.38f,0.20f,-1,64, TK_NONE,  -1},
    {"Wool",           0.92f,0.92f,0.90f,-1,64, TK_NONE,  -1},
    {"Feather",        0.95f,0.95f,0.92f,-1,64, TK_NONE,  -1},
};

inline int blockToItem(uint8_t b){
    switch(b){
        case B_GRASS:    return I_DIRT;
        case B_FARMLAND: return I_DIRT;
        case B_TABLE:    return I_TABLE;
        case B_IRON_ORE: return I_IRON_ORE;
        case B_DIRT:     return I_DIRT;
        case B_STONE:    return I_STONE;
        case B_LOG:      return I_LOG;
        case B_LEAVES:   return I_LEAVES;
        case B_SAND:     return I_SAND;
        case B_PLANK:    return I_PLANK;
        default:         return 0;
    }
}
inline bool isArmor(int id){ return id>0 && id<NUM_ITEMS && ITEMS[id].kind==TK_ARMOR; }
inline int armorSlot(int id){
    if(id==I_WOOD_HELMET||id==I_STONE_HELMET||id==I_IRON_HELMET) return 0;
    if(id==I_WOOD_CHEST||id==I_STONE_CHEST||id==I_IRON_CHEST) return 1;
    if(id==I_WOOD_LEGS||id==I_STONE_LEGS||id==I_IRON_LEGS) return 2;
    if(id==I_WOOD_BOOTS||id==I_STONE_BOOTS||id==I_IRON_BOOTS) return 3;
    return -1;
}

struct Recipe { int result, count; std::vector<std::pair<int,int>> need; };
std::vector<Recipe> recipes;
void initRecipes(){
    recipes.push_back({I_PLANK,     4, {{I_LOG,1}}});
    recipes.push_back({I_STICK,     4, {{I_PLANK,2}}});
    recipes.push_back({I_TABLE,     1, {{I_PLANK,4}}});
    recipes.push_back({I_IRON_INGOT,1, {{I_IRON_ORE,3}}});
    struct TierRecipe { int mat,pick,sword,axe,shovel,hoe,helmet,chest,legs,boots; };
    TierRecipe tr[] = {
        {I_PLANK,I_WOOD_PICK,I_WOOD_SWORD,I_WOOD_AXE,I_WOOD_SHOVEL,I_WOOD_HOE,I_WOOD_HELMET,I_WOOD_CHEST,I_WOOD_LEGS,I_WOOD_BOOTS},
        {I_STONE,I_STONE_PICK,I_STONE_SWORD,I_STONE_AXE,I_STONE_SHOVEL,I_STONE_HOE,I_STONE_HELMET,I_STONE_CHEST,I_STONE_LEGS,I_STONE_BOOTS},
        {I_IRON_INGOT,I_IRON_PICK,I_IRON_SWORD,I_IRON_AXE,I_IRON_SHOVEL,I_IRON_HOE,I_IRON_HELMET,I_IRON_CHEST,I_IRON_LEGS,I_IRON_BOOTS}
    };
    for(const TierRecipe& t:tr){
        recipes.push_back({t.pick,   1, {{t.mat,3},{I_STICK,2}}});
        recipes.push_back({t.sword,  1, {{t.mat,2},{I_STICK,1}}});
        recipes.push_back({t.axe,    1, {{t.mat,3},{I_STICK,2}}});
        recipes.push_back({t.shovel, 1, {{t.mat,1},{I_STICK,2}}});
        recipes.push_back({t.hoe,    1, {{t.mat,2},{I_STICK,2}}});
        recipes.push_back({t.helmet, 1, {{t.mat,5}}});
        recipes.push_back({t.chest,  1, {{t.mat,8}}});
        recipes.push_back({t.legs,   1, {{t.mat,7}}});
        recipes.push_back({t.boots,  1, {{t.mat,4}}});
    }
}

// ============================================================
//  5x7 位图字体
// ============================================================
const char* FONT_CHARS =
    " ABCDEFGHIJKLMNOPQRSTUVWXYZ"
    "abcdefghijklmnopqrstuvwxyz"
    "0123456789:.-+!?/()";
const int FONT_CHARS_LEN = 1+26+26+10+9; // 72

const char* FONT[72][7] = {
    {"     ","     ","     ","     ","     ","     ","     "},
    {" ### ","#   #","#   #","#####","#   #","#   #","#   #"}, // A
    {"#### ","#   #","#   #","#### ","#   #","#   #","#### "}, // B
    {" ####","#    ","#    ","#    ","#    ","#    "," ####"}, // C
    {"#### ","#   #","#   #","#   #","#   #","#   #","#### "}, // D
    {"#####","#    ","#    ","#### ","#    ","#    ","#####"}, // E
    {"#####","#    ","#    ","#### ","#    ","#    ","#    "}, // F
    {" ####","#    ","#    ","#  ##","#   #","#   #"," ####"}, // G
    {"#   #","#   #","#   #","#####","#   #","#   #","#   #"}, // H
    {"#####","  #  ","  #  ","  #  ","  #  ","  #  ","#####"}, // I
    {"#####","   # ","   # ","   # ","   # ","#  # "," ##  "}, // J
    {"#   #","#  # ","# #  ","##   ","# #  ","#  # ","#   #"}, // K
    {"#    ","#    ","#    ","#    ","#    ","#    ","#####"}, // L
    {"#   #","## ##","# # #","#   #","#   #","#   #","#   #"}, // M
    {"#   #","##  #","# # #","#  ##","#   #","#   #","#   #"}, // N
    {" ### ","#   #","#   #","#   #","#   #","#   #"," ### "}, // O
    {"#### ","#   #","#   #","#### ","#    ","#    ","#    "}, // P
    {" ### ","#   #","#   #","#   #","# # #","#  # "," ## #"}, // Q
    {"#### ","#   #","#   #","#### ","# #  ","#  # ","#   #"}, // R
    {" ####","#    ","#    "," ### ","    #","    #","#### "}, // S
    {"#####","  #  ","  #  ","  #  ","  #  ","  #  ","  #  "}, // T
    {"#   #","#   #","#   #","#   #","#   #","#   #"," ### "}, // U
    {"#   #","#   #","#   #","#   #","#   #"," # # ","  #  "}, // V
    {"#   #","#   #","#   #","#   #","# # #","## ##","#   #"}, // W
    {"#   #","#   #"," # # ","  #  "," # # ","#   #","#   #"}, // X
    {"#   #","#   #"," # # ","  #  ","  #  ","  #  ","  #  "}, // Y
    {"#####","    #","   # ","  #  "," #   ","#    ","#####"}, // Z
    {"     ","     "," ### ","#   #"," ####","#   #"," ####"}, // a
    {"#    ","#    ","#### ","#   #","#   #","#   #","#### "}, // b
    {"     ","     "," ### ","#   #","#    ","#   #"," ### "}, // c
    {"    #","    #"," ####","#   #","#   #","#   #"," ####"}, // d
    {"     ","     "," ### ","#   #","#####","#    "," ### "}, // e
    {"  ## "," #   ","#### "," #   "," #   "," #   "," #   "}, // f
    {"     ","     "," ####","#   #"," ####","    #"," ### "}, // g
    {"#    ","#    ","#### ","#   #","#   #","#   #","#   #"}, // h
    {"  #  ","     "," ##  ","  #  ","  #  ","  #  "," ### "}, // i
    {"   # ","     ","  ## ","   # ","   # ","   # "," ##  "}, // j
    {"#    ","#    ","#  # ","# #  ","##   ","# #  ","#  # "}, // k
    {" ##  ","  #  ","  #  ","  #  ","  #  ","  #  "," ### "}, // l
    {"     ","     ","## # ","# # #","# # #","#   #","#   #"}, // m
    {"     ","     ","#### ","#   #","#   #","#   #","#   #"}, // n
    {"     ","     "," ### ","#   #","#   #","#   #"," ### "}, // o
    {"     ","     ","#### ","#   #","#### ","#    ","#    "}, // p
    {"     ","     "," ####","#   #"," ####","    #","    #"}, // q
    {"     ","     ","# ## ","##  #","#    ","#    ","#    "}, // r
    {"     ","     "," ####","#    "," ### ","    #","#### "}, // s
    {" #   "," #   ","#### "," #   "," #   "," #   ","  ## "}, // t
    {"     ","     ","#   #","#   #","#   #","#   #"," ####"}, // u
    {"     ","     ","#   #","#   #","#   #"," # # ","  #  "}, // v
    {"     ","     ","#   #","#   #","# # #","# # #"," # # "}, // w
    {"     ","     ","#   #"," # # ","  #  "," # # ","#   #"}, // x
    {"     ","     ","#   #","#   #"," ####","    #"," ### "}, // y
    {"     ","     ","#####","   # ","  #  "," #   ","#####"}, // z
    {" ### ","#   #","#  ##","# # #","##  #","#   #"," ### "}, // 0
    {"  #  "," ##  ","  #  ","  #  ","  #  ","  #  "," ### "}, // 1
    {" ### ","#   #","    #","   # ","  #  "," #   ","#####"}, // 2
    {" ### ","#   #","    #"," ### ","    #","#   #"," ### "}, // 3
    {"   # ","  ## "," # # ","#  # ","#####","   # ","   # "}, // 4
    {"#####","#    ","#### ","    #","    #","#   #"," ### "}, // 5
    {" ### ","#   #","#    ","#### ","#   #","#   #"," ### "}, // 6
    {"#####","    #","   # ","  #  "," #   "," #   "," #   "}, // 7
    {" ### ","#   #","#   #"," ### ","#   #","#   #"," ### "}, // 8
    {" ### ","#   #","#   #"," ####","    #","#   #"," ### "}, // 9
    {"     ","  #  ","  #  ","     ","  #  ","  #  ","     "}, // :
    {"     ","     ","     ","     ","     ","     ","  #  "}, // .
    {"     ","     ","     "," ### ","     ","     ","     "}, // -
    {"     ","  #  ","  #  ","#####","  #  ","  #  ","     "}, // +
    {"  #  ","  #  ","  #  ","  #  ","  #  ","     ","  #  "}, // !
    {" ### ","#   #","    #","   # ","  #  ","     ","  #  "}, // ?
    {"    #","    #","   # ","  #  "," #   ","#    ","#    "}, // /
    {"   # ","  #  "," #   "," #   "," #   ","  #  ","   # "}, // (
    {" #   ","  #  ","   # ","   # ","   # ","  #  "," #   "}, // )
};
int charToGlyph[128];
void initFont(){
    for(int i=0;i<128;i++) charToGlyph[i]=-1;
    for(int i=0;i<FONT_CHARS_LEN;i++) charToGlyph[(unsigned char)FONT_CHARS[i]]=i;
}

// ============================================================
//  玩家 / 实体
// ============================================================
struct Player {
    Vec3 pos, vel;
    float yaw, pitch;
    int health, hunger;
    int invItem[36], invCount[36];
    int armor[4];
    int selected;
    bool onGround, dead;
    float maxAirY, fallDist;
    float hungerTimer, regenTimer, starveTimer;
    float attackCooldown, handSwing;
};
Player player;

enum EntityKind { E_ZOMBIE=0, E_COW, E_PIG, E_SHEEP, E_CHICKEN };
struct Entity {
    EntityKind kind;
    Vec3 pos, vel;
    float yaw, attackTimer, hurtFlash, wanderTimer;
    int health;
    bool alive;
};
std::vector<Entity> entities;

bool craftingOpen=false, inventoryOpen=false;
int cursorItem=0, cursorCount=0;
float hotbarNameTimer=0;
int hotbarNameSlot=-1;
int craftPage=0;

// ============================================================
//  顶点 & 网格
// ============================================================
struct Vertex { float x,y,z; float nx,ny,nz; float r,g,b; float u,v; };

static const int FACES[6][4][3] = {
    {{1,0,1},{1,0,0},{1,1,0},{1,1,1}},
    {{0,0,0},{0,0,1},{0,1,1},{0,1,0}},
    {{0,1,0},{0,1,1},{1,1,1},{1,1,0}},
    {{0,0,0},{1,0,0},{1,0,1},{0,0,1}},
    {{0,0,1},{1,0,1},{1,1,1},{0,1,1}},
    {{1,0,0},{0,0,0},{0,1,0},{1,1,0}},
};
static const float FN[6][3] = {
    {1,0,0},{-1,0,0},{0,1,0},{0,-1,0},{0,0,1},{0,0,-1}
};
static const int FACE_U[4]={0,1,1,0}, FACE_V[4]={0,0,1,1};

inline void tileUV(int tile,int corner,float& u,float& v){
    int tx=tile%ATLAS_TILES, ty=tile/ATLAS_TILES;
    u=(tx*TILE_PX + 0.5f + FACE_U[corner]*(TILE_PX-1))/ATLAS_PX;
    v=(ty*TILE_PX + 0.5f + FACE_V[corner]*(TILE_PX-1))/ATLAS_PX;
}

void buildChunkMesh(Chunk* c, std::vector<Vertex>& verts, std::vector<uint32_t>& inds){
    verts.clear(); inds.clear();
    static const int dx[6]={1,-1,0,0,0,0};
    static const int dy[6]={0,0,1,-1,0,0};
    static const int dz[6]={0,0,0,0,1,-1};
    int bx=c->cx*CS, bz=c->cz*CS;
    for(int y=0;y<WY;y++)
    for(int lz=0;lz<CS;lz++)
    for(int lx=0;lx<CS;lx++){
        uint8_t b=c->data[cidx(lx,y,lz)];
        if(b==B_AIR) continue;
        int gx=bx+lx, gz=bz+lz;
        for(int f=0;f<6;f++){
            if(getB(gx+dx[f],y+dy[f],gz+dz[f])!=B_AIR) continue;
            uint32_t base=(uint32_t)verts.size();
            int tile=BLOCKS[b].tile[f];
            for(int i=0;i<4;i++){
                Vertex vv;
                vv.x=(float)(gx+FACES[f][i][0]);
                vv.y=(float)(y+FACES[f][i][1]);
                vv.z=(float)(gz+FACES[f][i][2]);
                vv.nx=FN[f][0]; vv.ny=FN[f][1]; vv.nz=FN[f][2];
                float shade = (f==2)?1.0f:((f==3)?0.55f:0.82f);
                vv.r=shade; vv.g=shade; vv.b=shade;
                tileUV(tile,i,vv.u,vv.v);
                verts.push_back(vv);
            }
            inds.push_back(base+0); inds.push_back(base+1); inds.push_back(base+2);
            inds.push_back(base+0); inds.push_back(base+2); inds.push_back(base+3);
        }
    }
}

void uploadChunkMesh(Chunk* c, const std::vector<Vertex>& verts, const std::vector<uint32_t>& inds){
    if(!c->vao){ glGenVertexArrays(1,&c->vao); glGenBuffers(1,&c->vbo); glGenBuffers(1,&c->ebo); }
    glBindVertexArray(c->vao);
    glBindBuffer(GL_ARRAY_BUFFER,c->vbo);
    glBufferData(GL_ARRAY_BUFFER,verts.size()*sizeof(Vertex),verts.data(),GL_DYNAMIC_DRAW);
    glBindBuffer(GL_ELEMENT_ARRAY_BUFFER,c->ebo);
    glBufferData(GL_ELEMENT_ARRAY_BUFFER,inds.size()*sizeof(uint32_t),inds.data(),GL_DYNAMIC_DRAW);
    glVertexAttribPointer(0,3,GL_FLOAT,GL_FALSE,sizeof(Vertex),(void*)0);
    glEnableVertexAttribArray(0);
    glVertexAttribPointer(1,3,GL_FLOAT,GL_FALSE,sizeof(Vertex),(void*)(3*sizeof(float)));
    glEnableVertexAttribArray(1);
    glVertexAttribPointer(2,3,GL_FLOAT,GL_FALSE,sizeof(Vertex),(void*)(6*sizeof(float)));
    glEnableVertexAttribArray(2);
    glVertexAttribPointer(3,2,GL_FLOAT,GL_FALSE,sizeof(Vertex),(void*)(9*sizeof(float)));
    glEnableVertexAttribArray(3);
    c->idxCount=inds.size();
    c->dirty=false;
}

void disposeChunk(Chunk* c){
    if(c->vao){ glDeleteVertexArrays(1,&c->vao); glDeleteBuffers(1,&c->vbo); glDeleteBuffers(1,&c->ebo); }
    delete c;
}

void updateChunks(Vec3 pos,int budget){
    int pcx=floorDiv((int)floorf(pos.x),CS), pcz=floorDiv((int)floorf(pos.z),CS);
    for(int dz=-VIEW_CHUNKS;dz<=VIEW_CHUNKS;dz++)
    for(int dx=-VIEW_CHUNKS;dx<=VIEW_CHUNKS;dx++)
        ensureChunk(pcx+dx,pcz+dz);

    for(auto it=chunks.begin();it!=chunks.end();){
        Chunk* c=it->second;
        if(abs(c->cx-pcx)>VIEW_CHUNKS+1 || abs(c->cz-pcz)>VIEW_CHUNKS+1){
            disposeChunk(c);
            it=chunks.erase(it);
        } else ++it;
    }

    // buildChunkMesh 会通过 getB 生成邻区，可能导致 map 迭代器失效，先取快照
    std::vector<Chunk*> snapshot;
    snapshot.reserve(chunks.size());
    for(auto& kv:chunks) snapshot.push_back(kv.second);

    int done=0;
    for(Chunk* c:snapshot){
        if(done>=budget) break;
        auto it=chunks.find(chunkKey(c->cx,c->cz));
        if(it==chunks.end()||it->second!=c) continue; // 已卸载
        if(!c->dirty) continue;
        if(abs(c->cx-pcx)>VIEW_CHUNKS || abs(c->cz-pcz)>VIEW_CHUNKS) continue;
        std::vector<Vertex> vv; std::vector<uint32_t> ii;
        buildChunkMesh(c,vv,ii);
        uploadChunkMesh(c,vv,ii);
        done++;
    }
}

void buildUnitCube(std::vector<Vertex>& v, std::vector<uint32_t>& ind){
    for(int f=0;f<6;f++){
        uint32_t base=(uint32_t)v.size();
        for(int i=0;i<4;i++){
            Vertex vv;
            vv.x=(float)FACES[f][i][0]; vv.y=(float)FACES[f][i][1]; vv.z=(float)FACES[f][i][2];
            vv.nx=FN[f][0]; vv.ny=FN[f][1]; vv.nz=FN[f][2];
            vv.r=1; vv.g=1; vv.b=1; vv.u=0; vv.v=0;
            v.push_back(vv);
        }
        ind.push_back(base+0); ind.push_back(base+1); ind.push_back(base+2);
        ind.push_back(base+0); ind.push_back(base+2); ind.push_back(base+3);
    }
}
void buildUnitQuad(std::vector<Vertex>& v, std::vector<uint32_t>& ind){
    v={
        {0,0,0, 0,0,1, 1,1,1, 0,0}, {1,0,0, 0,0,1, 1,1,1, 0,0},
        {1,1,0, 0,0,1, 1,1,1, 0,0}, {0,1,0, 0,0,1, 1,1,1, 0,0}
    };
    ind={0,1,2, 0,2,3};
}

// ============================================================
//  光线投射
// ============================================================
struct RayHit {
    bool hit; int x,y,z; int nx,ny,nz; float dist; uint8_t block; int entity;
};
inline float entityRadius(EntityKind k){
    switch(k){ case E_COW: case E_PIG: case E_SHEEP: return 0.55f; case E_CHICKEN: return 0.30f; default: return 0.45f; }
}
inline float entityHeight(EntityKind k){
    switch(k){ case E_COW: case E_PIG: case E_SHEEP: return 1.45f; case E_CHICKEN: return 0.75f; default: return 1.8f; }
}

RayHit raycast(Vec3 o, Vec3 d, float maxDist, bool hitEntities){
    RayHit h{};
    h.hit=false; h.dist=maxDist; h.entity=-1;
    h.nx=h.ny=h.nz=0; h.block=0;

    if(hitEntities){
        for(size_t i=0;i<entities.size();i++){
            if(!entities[i].alive) continue;
            float rad=entityRadius(entities[i].kind);
            Vec3 ep={entities[i].pos.x, entities[i].pos.y+entityHeight(entities[i].kind)*0.5f, entities[i].pos.z};
            Vec3 oc=ep-o;
            float tca=dot(oc,d);
            if(tca<0) continue;
            float d2=dot(oc,oc)-tca*tca;
            if(d2<rad*rad){
                float thc=sqrtf(rad*rad-d2);
                float t0=tca-thc;
                if(t0>0 && t0<h.dist){
                    h.hit=true; h.dist=t0; h.entity=(int)i; h.block=0;
                }
            }
        }
        if(h.hit) return h;
    }
    h.hit=false; h.dist=maxDist; h.entity=-1;

    int x=(int)floorf(o.x), y=(int)floorf(o.y), z=(int)floorf(o.z);
    int sX=d.x>0?1:-1, sY=d.y>0?1:-1, sZ=d.z>0?1:-1;
    const float INF=1e30f;
    float tdx=d.x!=0?fabsf(1.0f/d.x):INF;
    float tdy=d.y!=0?fabsf(1.0f/d.y):INF;
    float tdz=d.z!=0?fabsf(1.0f/d.z):INF;
    float tmx=d.x!=0?((sX>0?(x+1-o.x):(o.x-x))*tdx):INF;
    float tmy=d.y!=0?((sY>0?(y+1-o.y):(o.y-y))*tdy):INF;
    float tmz=d.z!=0?((sZ>0?(z+1-o.z):(o.z-z))*tdz):INF;
    int lastAxis=-1;
    float t=0.0f;
    for(int i=0;i<220;i++){
        if(getB(x,y,z)!=B_AIR){
            h.hit=true; h.x=x; h.y=y; h.z=z; h.block=getB(x,y,z); h.dist=t;
            if(lastAxis==0) h.nx=-sX;
            else if(lastAxis==1) h.ny=-sY;
            else if(lastAxis==2) h.nz=-sZ;
            return h;
        }
        if(tmx<tmy && tmx<tmz){ t=tmx; x+=sX; tmx+=tdx; lastAxis=0; }
        else if(tmy<tmz){ t=tmy; y+=sY; tmy+=tdy; lastAxis=1; }
        else { t=tmz; z+=sZ; tmz+=tdz; lastAxis=2; }
        if(t>maxDist || y<0 || y>=WY) break;
    }
    return h;
}

bool collides(Vec3 p, float height=1.8f, float r=0.3f){
    int x0=(int)floorf(p.x-r), x1=(int)floorf(p.x+r);
    int y0=(int)floorf(p.y),   y1=(int)floorf(p.y+height);
    int z0=(int)floorf(p.z-r), z1=(int)floorf(p.z+r);
    for(int x=x0;x<=x1;x++)
    for(int y=y0;y<=y1;y++)
    for(int z=z0;z<=z1;z++)
        if(getB(x,y,z)!=B_AIR) return true;
    return false;
}

// ============================================================
//  着色器
// ============================================================
const char* VS = R"(
#version 330 core
layout(location=0) in vec3 aPos;
layout(location=1) in vec3 aNormal;
layout(location=2) in vec3 aColor;
layout(location=3) in vec2 aUV;
uniform mat4 uMVP;
uniform mat4 uModel;
uniform vec3 uTint;
out vec3 vNormal;
out vec3 vColor;
out vec2 vUV;
out vec3 vWorldPos;
void main(){
    gl_Position = uMVP * vec4(aPos,1.0);
    vNormal = normalize(mat3(uModel) * aNormal);
    vColor  = aColor * uTint;
    vUV = aUV;
    vWorldPos = (uModel * vec4(aPos,1.0)).xyz;
}
)";
const char* FS = R"(
#version 330 core
in vec3 vNormal;
in vec3 vColor;
in vec2 vUV;
in vec3 vWorldPos;
uniform vec3 uEye;
uniform int uUseFog;
uniform int uUseTex;
uniform sampler2D uTex;
out vec4 FragColor;
void main(){
    vec3 N = normalize(vNormal);
    vec3 L = normalize(vec3(0.4,0.9,0.3));
    float diff = max(dot(N,L),0.0);
    vec3 col = vColor * (0.45 + diff*0.65);
    if (uUseTex == 1) col *= texture(uTex, vUV).rgb;
    if (uUseFog == 1) {
        float dist = length(vWorldPos - uEye);
        float fog = clamp(1.0 - exp(-dist*0.016), 0.0, 0.9);
        vec3 sky = vec3(0.55,0.75,1.0);
        col = mix(col, sky, fog);
    }
    FragColor = vec4(col,1.0);
}
)";

GLuint compile(GLenum type,const char* src){
    GLuint s=glCreateShader(type);
    glShaderSource(s,1,&src,nullptr);
    glCompileShader(s);
    GLint ok; glGetShaderiv(s,GL_COMPILE_STATUS,&ok);
    if(!ok){ char log[2048]; glGetShaderInfoLog(s,sizeof(log),nullptr,log); fprintf(stderr,"%s\n",log); }
    return s;
}
GLuint makeProg(const char* vs,const char* fs){
    GLuint v=compile(GL_VERTEX_SHADER,vs), f=compile(GL_FRAGMENT_SHADER,fs);
    GLuint p=glCreateProgram();
    glAttachShader(p,v); glAttachShader(p,f); glLinkProgram(p);
    GLint ok; glGetProgramiv(p,GL_LINK_STATUS,&ok);
    if(!ok){ char log[2048]; glGetProgramInfoLog(p,sizeof(log),nullptr,log); fprintf(stderr,"%s\n",log); }
    glDeleteShader(v); glDeleteShader(f);
    return p;
}

GLuint g_prog;
GLint uMVP,uModel,uTint,uEye,uUseFog,uUseTex,uTex;
GLuint cubeVAO,cubeVBO,cubeEBO;
GLuint quadVAO,quadVBO,quadEBO;
GLuint textVAO,textVBO,textEBO;
size_t cubeIdxCount=0, quadIdxCount=0;

void setupStaticMesh(GLuint vao,GLuint vbo,GLuint ebo){
    glBindVertexArray(vao);
    glBindBuffer(GL_ARRAY_BUFFER,vbo);
    glBindBuffer(GL_ELEMENT_ARRAY_BUFFER,ebo);
    auto attr=[&](int loc,int n,int off){
        glVertexAttribPointer(loc,n,GL_FLOAT,GL_FALSE,sizeof(Vertex),(void*)(off*sizeof(float)));
        glEnableVertexAttribArray(loc);
    };
    attr(0,3,0); attr(1,3,3); attr(2,3,6); attr(3,2,9);
}

void drawText(const char* text,float x,float yBottom,float px,
              float r,float g,float b,const Mat4& hudProj){
    static std::vector<Vertex> verts;
    static std::vector<uint32_t> indices;
    verts.clear(); indices.clear();
    float cx=x;
    for(const char* p=text;*p;p++){
        int gi=charToGlyph[(unsigned char)*p];
        if(gi>=0){
            const char** glyph=FONT[gi];
            for(int row=0;row<7;row++)
            for(int col=0;col<5;col++){
                if(glyph[row][col]=='#'){
                    float gx=cx+col*px, gy=yBottom+(6-row)*px;
                    uint32_t base=(uint32_t)verts.size();
                    verts.push_back({gx,gy,0, 0,0,1, 1,1,1, 0,0});
                    verts.push_back({gx+px,gy,0, 0,0,1, 1,1,1, 0,0});
                    verts.push_back({gx+px,gy+px,0, 0,0,1, 1,1,1, 0,0});
                    verts.push_back({gx,gy+px,0, 0,0,1, 1,1,1, 0,0});
                    indices.push_back(base+0); indices.push_back(base+1); indices.push_back(base+2);
                    indices.push_back(base+0); indices.push_back(base+2); indices.push_back(base+3);
                }
            }
        }
        cx+=6*px;
    }
    if(verts.empty()) return;
    Mat4 idm=Mat4::id();
    glUniformMatrix4fv(uMVP,1,GL_FALSE,hudProj.m);
    glUniformMatrix4fv(uModel,1,GL_FALSE,idm.m);
    glUniform3f(uTint,r,g,b);
    glBindVertexArray(textVAO);
    glBindBuffer(GL_ARRAY_BUFFER,textVBO);
    glBufferData(GL_ARRAY_BUFFER,verts.size()*sizeof(Vertex),verts.data(),GL_DYNAMIC_DRAW);
    glBindBuffer(GL_ELEMENT_ARRAY_BUFFER,textEBO);
    glBufferData(GL_ELEMENT_ARRAY_BUFFER,indices.size()*sizeof(uint32_t),indices.data(),GL_DYNAMIC_DRAW);
    glDrawElements(GL_TRIANGLES,(GLsizei)indices.size(),GL_UNSIGNED_INT,0);
}

// ============================================================
//  输入
// ============================================================
double lastX=0,lastY=0,cursorX=0,cursorY=0;
bool firstMouse=true;
bool keys[512]={0};
bool mouseLeft=false,mouseRight=false,mouseLeftPrev=false,mouseRightPrev=false;

void keyCallback(GLFWwindow*,int key,int,int action,int){
    if(key<0||key>=512) return;
    if(action==GLFW_PRESS) keys[key]=true;
    if(action==GLFW_RELEASE) keys[key]=false;
}
void mouseCallback(GLFWwindow*,double x,double y){
    cursorX=x; cursorY=y;
    if(firstMouse){ lastX=x; lastY=y; firstMouse=false; return; }
    if(craftingOpen||inventoryOpen){ lastX=x; lastY=y; return; }
    float dx=(float)(x-lastX), dy=(float)(y-lastY);
    lastX=x; lastY=y;
    player.yaw += dx*0.0025f;
    player.pitch -= dy*0.0025f;
    if(player.pitch> 1.55f) player.pitch= 1.55f;
    if(player.pitch<-1.55f) player.pitch=-1.55f;
}
void mouseButtonCallback(GLFWwindow*,int button,int action,int){
    if(button==GLFW_MOUSE_BUTTON_LEFT)  mouseLeft  =(action==GLFW_PRESS);
    if(button==GLFW_MOUSE_BUTTON_RIGHT) mouseRight =(action==GLFW_PRESS);
}

// ============================================================
//  背包 / 合成
// ============================================================
bool addItem(int itemID,int n=1){
    if(itemID<=0||itemID>=NUM_ITEMS) return false;
    int maxStack=ITEMS[itemID].stackMax;
    for(int pass=0;pass<2&&n>0;pass++){
        int s=(pass==0)?0:9, e=(pass==0)?9:36;
        for(int i=s;i<e&&n>0;i++){
            if(player.invItem[i]==itemID&&player.invCount[i]<maxStack){
                int add=std::min(maxStack-player.invCount[i],n);
                player.invCount[i]+=add; n-=add;
            }
        }
    }
    while(n>0){
        int slot=-1;
        for(int i=0;i<9&&slot<0;i++) if(player.invItem[i]==0||player.invCount[i]==0) slot=i;
        for(int i=9;i<36&&slot<0;i++) if(player.invItem[i]==0||player.invCount[i]==0) slot=i;
        if(slot<0) return false;
        int add=std::min(maxStack,n);
        player.invItem[slot]=itemID; player.invCount[slot]=add; n-=add;
    }
    return true;
}
bool consumeItem(int itemID,int n=1){
    for(int i=0;i<36;i++)
        if(player.invItem[i]==itemID&&player.invCount[i]>=n){
            player.invCount[i]-=n;
            if(player.invCount[i]<=0){ player.invItem[i]=0; player.invCount[i]=0; }
            return true;
        }
    return false;
}
int countItem(int itemID){
    int c=0;
    for(int i=0;i<36;i++) if(player.invItem[i]==itemID) c+=player.invCount[i];
    return c;
}
int heldItem(){
    int s=player.selected;
    return player.invCount[s]>0?player.invItem[s]:0;
}

bool canCraft(const Recipe& r){
    for(auto& need:r.need) if(countItem(need.first)<need.second) return false;
    return true;
}
bool doCraft(int idx){
    if(idx<0||idx>=(int)recipes.size()) return false;
    Recipe& r=recipes[idx];
    if(!canCraft(r)) return false;
    for(auto& need:r.need) consumeItem(need.first,need.second);
    addItem(r.result,r.count);
    return true;
}
void damagePlayer(int dmg){
    if(player.dead||dmg<=0) return;
    float reduction=0;
    for(int i=0;i<4;i++) if(player.armor[i]>0)
        reduction += (ITEMS[player.armor[i]].tier+1)*0.09f;
    reduction=std::min(0.7f,reduction);
    int real=std::max(1,(int)ceilf(dmg*(1.0f-reduction)));
    player.health-=real;
    if(player.health<=0){ player.health=0; player.dead=true; }
}

// ============================================================
//  实体 / 动物
// ============================================================
void spawnEntity(EntityKind kind,Vec3 p){
    Entity e{};
    e.kind=kind; e.pos=p; e.vel={0,0,0};
    e.yaw=(float)(rand()%360)*3.14159f/180.0f;
    e.health=(kind==E_ZOMBIE)?10:6;
    e.attackTimer=0; e.hurtFlash=0; e.wanderTimer=0; e.alive=true;
    entities.push_back(e);
}
void spawnNear(Vec3 center,EntityKind kind){
    for(int a=0;a<24;a++){
        float ang=(float)(rand()%360)*3.14159f/180.0f;
        float dist=12.0f+(float)(rand()%22);
        int x=(int)floorf(center.x+cosf(ang)*dist);
        int z=(int)floorf(center.z+sinf(ang)*dist);
        int y=findGround(x,z);
        if(y<4||y>=WY-2) continue;
        if(getB(x,y,z)!=B_GRASS&&getB(x,y,z)!=B_SAND) continue;
        Vec3 p={(float)x+0.5f,(float)(y+1)+0.02f,(float)z+0.5f};
        if(collides(p,entityHeight(kind),0.3f)) continue;
        spawnEntity(kind,p);
        return;
    }
}
void damageEntity(int i,int dmg){
    if(i<0||i>=(int)entities.size()) return;
    Entity& e=entities[i];
    if(!e.alive) return;
    e.health-=dmg; e.hurtFlash=0.25f;
    if(e.health<=0){
        e.alive=false;
        switch(e.kind){
        case E_COW:    addItem(I_BEEF,2); addItem(I_LEATHER,1); break;
        case E_PIG:    addItem(I_PORK,2); break;
        case E_SHEEP:  addItem(I_MUTTON,2); addItem(I_WOOL,1); break;
        case E_CHICKEN:addItem(I_CHICKEN_MEAT,1); addItem(I_FEATHER,2); break;
        default: break;
        }
    }
}
void updateEntities(float dt){
    for(auto& e:entities){
        if(!e.alive) continue;
        if(e.hurtFlash>0) e.hurtFlash-=dt;
        if(e.kind==E_ZOMBIE){
            Vec3 to=player.pos-e.pos;
            float d=sqrtf(to.x*to.x+to.z*to.z);
            if(d>0.001f){
                Vec3 dir={to.x/d,0,to.z/d};
                e.yaw=atan2f(dir.x,dir.z);
                if(d>1.3f){ e.vel.x=dir.x*1.8f; e.vel.z=dir.z*1.8f; }
                else{
                    e.vel.x=e.vel.z=0;
                    e.attackTimer+=dt;
                    if(e.attackTimer>=1.0f){ e.attackTimer=0; damagePlayer(2); }
                }
            }
        }else{
            e.wanderTimer-=dt;
            if(e.wanderTimer<=0){
                e.wanderTimer=2.0f+(float)(rand()%400)/100.0f;
                if((rand()%3)==0) e.vel.x=e.vel.z=0;
                else{
                    float ang=(float)(rand()%360)*3.14159f/180.0f;
                    float sp=0.6f+(float)(rand()%50)/100.0f;
                    e.yaw=ang; e.vel.x=cosf(ang)*sp; e.vel.z=sinf(ang)*sp;
                }
            }
        }
        e.vel.y-=22.0f*dt;
        if(e.vel.y<-40.0f) e.vel.y=-40.0f;
        Vec3 np=e.pos; np.x+=e.vel.x*dt;
        if(!collides(np,entityHeight(e.kind),0.3f)) e.pos.x=np.x; else e.vel.x=0;
        np=e.pos; np.z+=e.vel.z*dt;
        if(!collides(np,entityHeight(e.kind),0.3f)) e.pos.z=np.z; else e.vel.z=0;
        np=e.pos; np.y+=e.vel.y*dt;
        if(!collides(np,entityHeight(e.kind),0.3f)) e.pos.y=np.y;
        else e.vel.y=0;
        if(e.pos.y<0) e.pos.y=1;
    }
    entities.erase(std::remove_if(entities.begin(),entities.end(),
                    [](const Entity& e){return !e.alive;}),entities.end());

    int animals=0,zombies=0;
    for(auto& e:entities){ if(e.kind==E_ZOMBIE) zombies++; else animals++; }
    if(animals<16 && (float)rand()/RAND_MAX < dt*0.8f){
        EntityKind ks[]={E_COW,E_PIG,E_SHEEP,E_CHICKEN};
        spawnNear(player.pos,ks[rand()%4]);
    }
    if(zombies<5 && (float)rand()/RAND_MAX < dt*0.25f)
        spawnNear(player.pos,E_ZOMBIE);
}

// ============================================================
//  玩家初始化
// ============================================================
void initPlayer(){
    int sx=0, sz=0, sy=findGround(sx,sz);
    if(sy<0) sy=20;
    player.pos={(float)sx+0.5f,(float)(sy+1)+0.05f,(float)sz+0.5f};
    player.vel={0,0,0};
    player.yaw=0; player.pitch=-0.1f;
    player.health=20; player.hunger=20;
    player.selected=0; player.onGround=false; player.dead=false;
    player.maxAirY=player.pos.y; player.fallDist=0;
    player.hungerTimer=player.regenTimer=player.starveTimer=0;
    player.attackCooldown=player.handSwing=0;
    for(int i=0;i<36;i++){ player.invItem[i]=0; player.invCount[i]=0; }
    for(int i=0;i<4;i++) player.armor[i]=0;
    addItem(I_LOG,8);
    addItem(I_TABLE,1);
}

// ============================================================
//  背包布局
// ============================================================
const int INV_COLS=9, INV_MAIN_ROWS=3;
const float INV_SLOT=56.0f, INV_GAP=6.0f, INV_PAD=30.0f, INV_EXTRA_GAP=16.0f;
struct SlotLayout { float x,y,size; int index; };
void computeInventoryLayout(float fbW,float fbH,SlotLayout slots[36]){
    float stride=INV_SLOT+INV_GAP;
    float gridW=INV_COLS*INV_SLOT+(INV_COLS-1)*INV_GAP;
    float panelW=gridW+2*INV_PAD;
    float panelH=2*INV_PAD+4*INV_SLOT+2*INV_GAP+INV_EXTRA_GAP;
    float panelX=(fbW-panelW)*0.5f;
    float panelTopY=(fbH-panelH)*0.5f+panelH;
    float mainX=panelX+INV_PAD;
    float mainRow0Top=panelTopY-INV_PAD;
    int k=0;
    for(int r=0;r<INV_MAIN_ROWS;r++){
        float rowTop=mainRow0Top-r*stride;
        for(int c=0;c<INV_COLS;c++){
            slots[k].x=mainX+c*stride; slots[k].y=rowTop-INV_SLOT;
            slots[k].size=INV_SLOT; slots[k].index=9+r*INV_COLS+c; k++;
        }
    }
    float hotbarTop=mainRow0Top-3*stride+INV_GAP-INV_EXTRA_GAP;
    for(int c=0;c<INV_COLS;c++){
        slots[k].x=mainX+c*stride; slots[k].y=hotbarTop-INV_SLOT;
        slots[k].size=INV_SLOT; slots[k].index=c; k++;
    }
}

// 通用物品图标（使用外部传入的矩形绘制函数）
template<typename DrawRect>
void drawItemIcon(int id,float x,float y,float s,DrawRect drawRect){
    if(id<=0||id>=NUM_ITEMS) return;
    const ItemDef& it=ITEMS[id];
    if(it.kind==TK_PICK||it.kind==TK_AXE||it.kind==TK_SHOVEL||it.kind==TK_HOE||it.kind==TK_SWORD){
        drawRect(x+s*0.44f,y+s*0.15f,s*0.12f,s*0.72f,0.42f,0.29f,0.15f);
        if(it.kind==TK_SWORD){
            drawRect(x+s*0.40f,y+s*0.55f,s*0.20f,s*0.35f,it.r,it.g,it.b);
            drawRect(x+s*0.28f,y+s*0.48f,s*0.44f,s*0.08f,it.r*0.8f,it.g*0.8f,it.b*0.8f);
        }else if(it.kind==TK_PICK){
            drawRect(x+s*0.20f,y+s*0.70f,s*0.60f,s*0.10f,it.r,it.g,it.b);
        }else if(it.kind==TK_AXE){
            drawRect(x+s*0.50f,y+s*0.62f,s*0.32f,s*0.18f,it.r,it.g,it.b);
        }else if(it.kind==TK_SHOVEL){
            drawRect(x+s*0.30f,y+s*0.70f,s*0.40f,s*0.12f,it.r,it.g,it.b);
        }else{
            drawRect(x+s*0.50f,y+s*0.66f,s*0.36f,s*0.09f,it.r,it.g,it.b);
        }
    }else if(it.kind==TK_ARMOR){
        drawRect(x+s*0.22f,y+s*0.18f,s*0.56f,s*0.64f,it.r,it.g,it.b);
        drawRect(x+s*0.34f,y+s*0.08f,s*0.32f,s*0.16f,it.r*0.9f,it.g*0.9f,it.b*0.9f);
    }else{
        drawRect(x+s*0.12f,y+s*0.12f,s*0.76f,s*0.76f,it.r,it.g,it.b);
    }
}

// ============================================================
//  主函数
// ============================================================
int main(){
    if(!glfwInit()){ fprintf(stderr,"GLFW init failed\n"); return 1; }
    glfwWindowHint(GLFW_CONTEXT_VERSION_MAJOR,3);
    glfwWindowHint(GLFW_CONTEXT_VERSION_MINOR,3);
    glfwWindowHint(GLFW_OPENGL_PROFILE,GLFW_OPENGL_CORE_PROFILE);
#ifdef __APPLE__
    glfwWindowHint(GLFW_OPENGL_FORWARD_COMPAT,GL_TRUE);
#endif
    GLFWwindow* win=glfwCreateWindow(1280,720,"VoxelCraft Survival Plus",nullptr,nullptr);
    if(!win){ fprintf(stderr,"window failed\n"); glfwTerminate(); return 1; }
    glfwMakeContextCurrent(win);
    glfwSwapInterval(1);
    if(!gladLoadGLLoader((GLADloadproc)glfwGetProcAddress)){
        fprintf(stderr,"GLAD failed\n"); return 1;
    }
    printf("OpenGL %s\n",glGetString(GL_VERSION));

    glfwSetCursorPosCallback(win,mouseCallback);
    glfwSetKeyCallback(win,keyCallback);
    glfwSetMouseButtonCallback(win,mouseButtonCallback);
    glfwSetInputMode(win,GLFW_CURSOR,GLFW_CURSOR_DISABLED);
    glEnable(GL_DEPTH_TEST);
    glEnable(GL_CULL_FACE);
    glCullFace(GL_BACK);
    glFrontFace(GL_CCW);
    glClearColor(0.55f,0.75f,1.0f,1.0f);

    initFont();
    initRecipes();
    uploadAtlas();

    g_prog=makeProg(VS,FS);
    uMVP=glGetUniformLocation(g_prog,"uMVP");
    uModel=glGetUniformLocation(g_prog,"uModel");
    uTint=glGetUniformLocation(g_prog,"uTint");
    uEye=glGetUniformLocation(g_prog,"uEye");
    uUseFog=glGetUniformLocation(g_prog,"uUseFog");
    uUseTex=glGetUniformLocation(g_prog,"uUseTex");
    uTex=glGetUniformLocation(g_prog,"uTex");
    glUseProgram(g_prog);
    glActiveTexture(GL_TEXTURE0);
    glBindTexture(GL_TEXTURE_2D,g_texAtlas);
    glUniform1i(uTex,0);

    glGenVertexArrays(1,&cubeVAO); glGenBuffers(1,&cubeVBO); glGenBuffers(1,&cubeEBO);
    glGenVertexArrays(1,&quadVAO); glGenBuffers(1,&quadVBO); glGenBuffers(1,&quadEBO);
    glGenVertexArrays(1,&textVAO); glGenBuffers(1,&textVBO); glGenBuffers(1,&textEBO);
    {
        std::vector<Vertex> cv; std::vector<uint32_t> ci;
        buildUnitCube(cv,ci);
        glBindVertexArray(cubeVAO);
        glBindBuffer(GL_ARRAY_BUFFER,cubeVBO);
        glBufferData(GL_ARRAY_BUFFER,cv.size()*sizeof(Vertex),cv.data(),GL_STATIC_DRAW);
        glBindBuffer(GL_ELEMENT_ARRAY_BUFFER,cubeEBO);
        glBufferData(GL_ELEMENT_ARRAY_BUFFER,ci.size()*sizeof(uint32_t),ci.data(),GL_STATIC_DRAW);
        cubeIdxCount=ci.size();
        setupStaticMesh(cubeVAO,cubeVBO,cubeEBO);
    }
    {
        std::vector<Vertex> qv; std::vector<uint32_t> qi;
        buildUnitQuad(qv,qi);
        glBindVertexArray(quadVAO);
        glBindBuffer(GL_ARRAY_BUFFER,quadVBO);
        glBufferData(GL_ARRAY_BUFFER,qv.size()*sizeof(Vertex),qv.data(),GL_STATIC_DRAW);
        glBindBuffer(GL_ELEMENT_ARRAY_BUFFER,quadEBO);
        glBufferData(GL_ELEMENT_ARRAY_BUFFER,qi.size()*sizeof(uint32_t),qi.data(),GL_STATIC_DRAW);
        quadIdxCount=qi.size();
        setupStaticMesh(quadVAO,quadVBO,quadEBO);
    }
    setupStaticMesh(textVAO,textVBO,textEBO);

    initPlayer();
    for(int i=0;i<3;i++) spawnNear(player.pos,E_ZOMBIE);
    for(int i=0;i<4;i++) spawnNear(player.pos,E_COW);
    for(int i=0;i<3;i++) spawnNear(player.pos,E_PIG);
    for(int i=0;i<3;i++) spawnNear(player.pos,E_SHEEP);
    for(int i=0;i<4;i++) spawnNear(player.pos,E_CHICKEN);

    double lastTime=glfwGetTime();
    double fpsTimer=0;
    int fpsCount=0;
    bool prevInvKey=false;
    bool prevCraftKey[7]={false};
    bool prevPagePrev=false,prevPageNext=false;
    int prevSelected=0;

    while(!glfwWindowShouldClose(win)){
        glfwPollEvents();
        double now=glfwGetTime();
        float dt=(float)(now-lastTime);
        lastTime=now;
        if(dt>0.1f) dt=0.1f;

        // ESC
        if(keys[GLFW_KEY_ESCAPE]){
            if(inventoryOpen){
                inventoryOpen=false;
                if(cursorItem>0&&cursorCount>0){ addItem(cursorItem,cursorCount); cursorItem=0; cursorCount=0; }
                glfwSetInputMode(win,GLFW_CURSOR,GLFW_CURSOR_DISABLED); firstMouse=true;
            }else if(craftingOpen){
                craftingOpen=false;
                glfwSetInputMode(win,GLFW_CURSOR,GLFW_CURSOR_DISABLED); firstMouse=true;
            }else glfwSetWindowShouldClose(win,GLFW_TRUE);
            keys[GLFW_KEY_ESCAPE]=false;
        }

        float cosP=cosf(player.pitch), sinP=sinf(player.pitch);
        float cosY=cosf(player.yaw),   sinY=sinf(player.yaw);
        Vec3 fwd={sinY*cosP,sinP,-cosY*cosP};
        Vec3 fwdFlat=norm(Vec3{fwd.x,0,fwd.z});
        Vec3 right=norm(cross(fwd,Vec3{0,1,0}));

        bool invKeyNow=keys[GLFW_KEY_E];
        if(invKeyNow&&!prevInvKey&&!craftingOpen&&!player.dead){
            inventoryOpen=!inventoryOpen;
            if(inventoryOpen) glfwSetInputMode(win,GLFW_CURSOR,GLFW_CURSOR_NORMAL);
            else{
                if(cursorItem>0&&cursorCount>0){ addItem(cursorItem,cursorCount); cursorItem=0; cursorCount=0; }
                glfwSetInputMode(win,GLFW_CURSOR,GLFW_CURSOR_DISABLED); firstMouse=true;
            }
        }
        prevInvKey=invKeyNow;

        int fbW,fbH;
        glfwGetFramebufferSize(win,&fbW,&fbH);
        int winW,winH;
        glfwGetWindowSize(win,&winW,&winH);
        float mouseFbX=(float)cursorX*(float)fbW/(float)(winW>0?winW:1);
        float mouseFbY=(float)(winH-cursorY)*(float)fbH/(float)(winH>0?winH:1);
        SlotLayout slots[36];
        computeInventoryLayout((float)fbW,(float)fbH,slots);

        if(inventoryOpen){
            int hovered=-1;
            for(int i=0;i<36;i++)
                if(mouseFbX>=slots[i].x&&mouseFbX<slots[i].x+slots[i].size&&
                   mouseFbY>=slots[i].y&&mouseFbY<slots[i].y+slots[i].size){ hovered=slots[i].index; break; }

            if(mouseLeft&&!mouseLeftPrev&&hovered>=0){
                int& sItem=player.invItem[hovered];
                int& sCount=player.invCount[hovered];
                if(cursorItem==0){
                    if(sItem>0&&sCount>0){ cursorItem=sItem; cursorCount=sCount; sItem=0; sCount=0; }
                }else{
                    if(sItem==0||sCount==0){ sItem=cursorItem; sCount=cursorCount; cursorItem=0; cursorCount=0; }
                    else if(sItem==cursorItem){
                        int add=std::min(ITEMS[cursorItem].stackMax-sCount,cursorCount);
                        sCount+=add; cursorCount-=add;
                        if(cursorCount<=0){ cursorItem=0; cursorCount=0; }
                    }else{ std::swap(sItem,cursorItem); std::swap(sCount,cursorCount); }
                }
            }
            if(mouseRight&&!mouseRightPrev&&hovered>=0){
                int& sItem=player.invItem[hovered];
                int& sCount=player.invCount[hovered];
                if(cursorItem==0&&isArmor(sItem)&&sCount>0){
                    int as=armorSlot(sItem);
                    int old=player.armor[as];
                    player.armor[as]=sItem;
                    if(old>0){ sItem=old; sCount=1; }
                    else{ sItem=0; sCount=0; }
                }else if(cursorItem==0){
                    if(sItem>0&&sCount>0){
                        int half=(sCount+1)/2;
                        cursorItem=sItem; cursorCount=half; sCount-=half;
                        if(sCount<=0){ sItem=0; sCount=0; }
                    }
                }else{
                    if(sItem==0||sCount==0){ sItem=cursorItem; sCount=1; cursorCount--; if(cursorCount<=0){cursorItem=0;cursorCount=0;} }
                    else if(sItem==cursorItem&&sCount<ITEMS[cursorItem].stackMax){
                        sCount++; cursorCount--; if(cursorCount<=0){cursorItem=0;cursorCount=0;}
                    }
                }
            }
        }

        if(craftingOpen){
            int pages=(int)((recipes.size()+5)/6);
            for(int i=0;i<6;i++) if(keys[GLFW_KEY_1+i]&&!prevCraftKey[i]) doCraft(craftPage*6+i);
            bool pPrev=keys[GLFW_KEY_Z], pNext=keys[GLFW_KEY_X];
            if(pPrev&&!prevPagePrev) craftPage=(craftPage-1+pages)%pages;
            if(pNext&&!prevPageNext) craftPage=(craftPage+1)%pages;
            prevPagePrev=pPrev; prevPageNext=pNext;
            for(int i=0;i<6;i++) prevCraftKey[i]=keys[GLFW_KEY_1+i];
            mouseLeftPrev=mouseLeft; mouseRightPrev=mouseRight;
        }else if(!player.dead&&!inventoryOpen){
            // 移动
            Vec3 moveDir={0,0,0};
            if(keys[GLFW_KEY_W]) moveDir=moveDir+fwdFlat;
            if(keys[GLFW_KEY_S]) moveDir=moveDir-fwdFlat;
            if(keys[GLFW_KEY_A]) moveDir=moveDir-right;
            if(keys[GLFW_KEY_D]) moveDir=moveDir+right;
            moveDir=norm(moveDir);
            float speed=keys[GLFW_KEY_LEFT_SHIFT]?6.5f:4.3f;
            player.vel.x=moveDir.x*speed; player.vel.z=moveDir.z*speed;
            if(keys[GLFW_KEY_SPACE]&&player.onGround){ player.vel.y=8.5f; player.onGround=false; }
            player.vel.y-=25.0f*dt;
            if(player.vel.y<-50.0f) player.vel.y=-50.0f;
            Vec3 np=player.pos; np.x+=player.vel.x*dt;
            if(!collides(np)) player.pos.x=np.x;
            np=player.pos; np.z+=player.vel.z*dt;
            if(!collides(np)) player.pos.z=np.z;
            player.onGround=false;
            np=player.pos; np.y+=player.vel.y*dt;
            if(!collides(np)) player.pos.y=np.y;
            else{ if(player.vel.y<0) player.onGround=true; player.vel.y=0; }

            // 掉落伤害与饥饿
            if(player.onGround){
                if(player.fallDist>3.0f) damagePlayer((int)floorf(player.fallDist-3.0f));
                player.fallDist=0; player.maxAirY=player.pos.y;
            }else{
                if(player.pos.y>player.maxAirY) player.maxAirY=player.pos.y;
                player.fallDist=player.maxAirY-player.pos.y;
            }
            player.hungerTimer+=dt;
            if(player.hungerTimer>=3.0f){ player.hungerTimer=0; if(player.hunger>0) player.hunger--; }
            if(player.hunger<=0){
                player.starveTimer+=dt;
                if(player.starveTimer>=2.0f){ player.starveTimer=0; damagePlayer(1); }
            }else player.starveTimer=0;
            if(player.hunger>16&&player.health<20&&player.health>0){
                player.regenTimer+=dt;
                if(player.regenTimer>=4.0f){ player.regenTimer=0; player.health++; player.hunger--; }
            }else player.regenTimer=0;
            if(player.attackCooldown>0) player.attackCooldown-=dt;
            if(player.handSwing>0){ player.handSwing-=dt*3.0f; if(player.handSwing<0) player.handSwing=0; }

            updateEntities(dt);

            Vec3 eye={player.pos.x,player.pos.y+1.6f,player.pos.z};
            int held=heldItem();
            int heldKind=held>0?ITEMS[held].kind:TK_NONE;
            int heldTier=held>0?ITEMS[held].tier:-1;

            if(mouseLeft&&!mouseLeftPrev&&player.attackCooldown<=0){
                RayHit h=raycast(eye,fwd,5.0f,true);
                player.attackCooldown=0.35f; player.handSwing=1.0f;
                if(h.hit&&h.entity>=0){
                    int dmg=1;
                    if(heldKind==TK_SWORD) dmg=3+heldTier*2;
                    else if(heldKind==TK_AXE) dmg=2+heldTier*2;
                    else if(heldKind==TK_PICK) dmg=2+heldTier;
                    damageEntity(h.entity,dmg);
                }else if(h.hit){
                    uint8_t blk=h.block;
                    if(heldKind==TK_HOE&&(blk==B_GRASS||blk==B_DIRT)){
                        setB(h.x,h.y,h.z,B_FARMLAND);
                    }else{
                        bool ok=true;
                        if(blk==B_STONE||blk==B_IRON_ORE){
                            ok=(heldKind==TK_PICK)&&(blk==B_STONE||heldTier>=1);
                        }else if(blk==B_LOG||blk==B_PLANK||blk==B_TABLE||blk==B_LEAVES){
                            ok=true; // 徒手也可采集，斧头效率相同
                        }
                        if(ok){
                            setB(h.x,h.y,h.z,B_AIR);
                            int drop=blockToItem(blk);
                            if(drop>0) addItem(drop,1);
                            if(blk==B_GRASS && rand()%100<25) addItem(I_APPLE,1);
                        }
                    }
                }
            }
            if(mouseRight&&!mouseRightPrev){
                RayHit h=raycast(eye,fwd,5.0f,false);
                if(h.hit){
                    if(h.block==B_TABLE){
                        craftingOpen=true; craftPage=0;
                        glfwSetInputMode(win,GLFW_CURSOR,GLFW_CURSOR_NORMAL);
                    }else{
                        int hID=heldItem();
                        if(hID>0&&ITEMS[hID].blockID>0){
                            int nx=h.x+h.nx, ny=h.y+h.ny, nz=h.z+h.nz;
                            if(getB(nx,ny,nz)==B_AIR){
                                setB(nx,ny,nz,(uint8_t)ITEMS[hID].blockID);
                                player.invCount[player.selected]--;
                                if(player.invCount[player.selected]<=0){
                                    player.invItem[player.selected]=0; player.invCount[player.selected]=0;
                                }
                            }
                        }
                    }
                }
            }

            for(int i=0;i<9;i++) if(keys[GLFW_KEY_1+i]){ player.selected=i; break; }
            if(player.selected!=prevSelected){ hotbarNameTimer=2.5f; hotbarNameSlot=player.selected; }
            prevSelected=player.selected;

            static bool prevC=false,prevV=false,prevT=false,prevF=false;
            bool cNow=keys[GLFW_KEY_C],vNow=keys[GLFW_KEY_V];
            bool tNow=keys[GLFW_KEY_T],fNow=keys[GLFW_KEY_F];
            if(cNow&&!prevC) doCraft(0);
            if(vNow&&!prevV) doCraft(1);
            if(tNow&&!prevT) doCraft(2);
            if(fNow&&!prevF&&player.hunger<20){
                int foods[]={I_APPLE,I_BEEF,I_PORK,I_MUTTON,I_CHICKEN_MEAT};
                for(int fd:foods) if(consumeItem(fd,1)){ player.hunger=std::min(20,player.hunger+6); break; }
            }
            prevC=cNow; prevV=vNow; prevT=tNow; prevF=fNow;
        }

        if(hotbarNameTimer>0) hotbarNameTimer-=dt;
        updateChunks(player.pos,6);

        // ========================================================
        //  渲染
        // ========================================================
        glViewport(0,0,fbW,fbH);
        glClearColor(0.55f,0.75f,1.0f,1.0f);
        glClear(GL_COLOR_BUFFER_BIT|GL_DEPTH_BUFFER_BIT);
        Vec3 eye={player.pos.x,player.pos.y+1.6f,player.pos.z};
        Mat4 proj=Mat4::persp(1.2f,(float)fbW/(float)fbH,0.05f,400.0f);
        Mat4 view=Mat4::lookAt(eye,eye+fwd,Vec3{0,1,0});
        Mat4 vp=proj*view;
        glUseProgram(g_prog);
        glUniform3f(uEye,eye.x,eye.y,eye.z);
        Mat4 idm=Mat4::id();

        // 世界（带纹理）
        glUniform1i(uUseFog,1);
        glUniform1i(uUseTex,1);
        glUniformMatrix4fv(uMVP,1,GL_FALSE,vp.m);
        glUniformMatrix4fv(uModel,1,GL_FALSE,idm.m);
        glUniform3f(uTint,1,1,1);
        glActiveTexture(GL_TEXTURE0);
        glBindTexture(GL_TEXTURE_2D,g_texAtlas);
        for(auto& kv:chunks){
            Chunk* c=kv.second;
            if(!c->idxCount) continue;
            glBindVertexArray(c->vao);
            glDrawElements(GL_TRIANGLES,(GLsizei)c->idxCount,GL_UNSIGNED_INT,0);
        }

        // 实体（纯色）
        glUniform1i(uUseTex,0);
        bool eHurt=false;
        auto drawPart=[&](Vec3 base,float yaw,float lx,float ly,float lz,
                          float sx,float sy,float sz,float r,float g,float b){
            Mat4 model=Mat4::trans(base.x,base.y,base.z)*Mat4::rotY(yaw)*
                       Mat4::trans(lx-sx*0.5f,ly-sy*0.5f,lz-sz*0.5f)*Mat4::scal(sx,sy,sz);
            glUniformMatrix4fv(uMVP,1,GL_FALSE,(vp*model).m);
            glUniformMatrix4fv(uModel,1,GL_FALSE,model.m);
            if(eHurt) glUniform3f(uTint,1.0f,0.35f,0.35f);
            else      glUniform3f(uTint,r,g,b);
            glBindVertexArray(cubeVAO);
            glDrawElements(GL_TRIANGLES,(GLsizei)cubeIdxCount,GL_UNSIGNED_INT,0);
        };
        for(auto& e:entities){
            if(!e.alive) continue;
            eHurt=e.hurtFlash>0;
            if(e.kind==E_ZOMBIE){
                drawPart(e.pos,e.yaw,0,0.65f,0, 0.60f,1.05f,0.35f, 0.30f,0.55f,0.30f);
                drawPart(e.pos,e.yaw,0,1.42f,0, 0.42f,0.42f,0.42f, 0.38f,0.62f,0.36f);
                drawPart(e.pos,e.yaw,-0.42f,0.75f,0, 0.18f,0.75f,0.18f, 0.30f,0.55f,0.30f);
                drawPart(e.pos,e.yaw, 0.42f,0.75f,0, 0.18f,0.75f,0.18f, 0.30f,0.55f,0.30f);
            }else if(e.kind==E_CHICKEN){
                drawPart(e.pos,e.yaw,0,0.32f,0, 0.42f,0.38f,0.36f, 0.94f,0.82f,0.42f);
                drawPart(e.pos,e.yaw,0,0.60f,0.22f, 0.26f,0.26f,0.26f, 0.96f,0.86f,0.48f);
                drawPart(e.pos,e.yaw,0,0.58f,0.42f, 0.12f,0.08f,0.14f, 0.95f,0.55f,0.15f);
            }else{
                float br=0.58f,bg=0.40f,bb2=0.26f,hr=0.55f,hg=0.38f,hb=0.24f;
                if(e.kind==E_PIG){ br=0.88f;bg=0.66f;bb2=0.66f; hr=0.90f;hg=0.70f;hb=0.70f; }
                if(e.kind==E_SHEEP){ br=0.92f;bg=0.92f;bb2=0.90f; hr=0.25f;hg=0.25f;hb=0.26f; }
                drawPart(e.pos,e.yaw,0,0.82f,0, 1.05f,0.70f,0.58f, br,bg,bb2);
                drawPart(e.pos,e.yaw,0.70f,1.02f,0, 0.42f,0.42f,0.42f, hr,hg,hb);
                drawPart(e.pos,e.yaw,-0.36f,0.25f, 0.20f, 0.16f,0.50f,0.16f, hr*0.8f,hg*0.8f,hb*0.8f);
                drawPart(e.pos,e.yaw, 0.36f,0.25f, 0.20f, 0.16f,0.50f,0.16f, hr*0.8f,hg*0.8f,hb*0.8f);
                drawPart(e.pos,e.yaw,-0.36f,0.25f,-0.20f, 0.16f,0.50f,0.16f, hr*0.8f,hg*0.8f,hb*0.8f);
                drawPart(e.pos,e.yaw, 0.36f,0.25f,-0.20f, 0.16f,0.50f,0.16f, hr*0.8f,hg*0.8f,hb*0.8f);
            }
        }

        // 手臂 + 手持装备
        if(!player.dead&&!craftingOpen&&!inventoryOpen){
            glClear(GL_DEPTH_BUFFER_BIT);
            glUniform1i(uUseFog,0);
            auto drawCamCube=[&](Vec3 c,Vec3 s,float r,float g,float b){
                Mat4 model=Mat4::trans(c.x-s.x*0.5f,c.y-s.y*0.5f,c.z-s.z*0.5f)*Mat4::scal(s.x,s.y,s.z);
                glUniformMatrix4fv(uMVP,1,GL_FALSE,(proj*model).m);
                glUniformMatrix4fv(uModel,1,GL_FALSE,model.m);
                glUniform3f(uTint,r,g,b);
                glBindVertexArray(cubeVAO);
                glDrawElements(GL_TRIANGLES,(GLsizei)cubeIdxCount,GL_UNSIGNED_INT,0);
            };
            float swing=sinf(player.handSwing*3.14159f)*0.3f;
            float sx=swing, sy=-swing*0.3f;
            drawCamCube({0.38f+sx,-0.38f+sy,-0.55f},{0.16f,0.16f,0.45f},0.95f,0.75f,0.60f);
            drawCamCube({0.40f+sx,-0.34f+sy,-0.90f},{0.22f,0.22f,0.22f},0.98f,0.78f,0.62f);
            int item=heldItem();
            if(item>0&&ITEMS[item].kind>=TK_PICK&&ITEMS[item].kind<=TK_HOE){
                const ItemDef& it=ITEMS[item];
                float wr=0.45f,wg=0.30f,wb=0.15f;
                float hR=it.r,hG=it.g,hB=it.b;
                if(it.kind==TK_SWORD){
                    drawCamCube({0.40f+sx,-0.35f+sy,-0.90f},{0.06f,0.18f,0.06f},wr,wg,wb);
                    drawCamCube({0.40f+sx,-0.24f+sy,-0.90f},{0.20f,0.05f,0.07f},wr*1.1f,wg*1.1f,wb*1.1f);
                    drawCamCube({0.40f+sx, 0.04f+sy,-0.90f},{0.08f,0.48f,0.04f},hR,hG,hB);
                    drawCamCube({0.40f+sx, 0.30f+sy,-0.90f},{0.06f,0.10f,0.03f},hR*1.05f,hG*1.05f,hB*1.05f);
                }else{
                    drawCamCube({0.40f+sx,-0.25f+sy,-0.90f},{0.055f,0.55f,0.055f},wr,wg,wb);
                    if(it.kind==TK_PICK){
                        drawCamCube({0.40f+sx,0.03f+sy,-0.90f},{0.40f,0.075f,0.075f},hR,hG,hB);
                        drawCamCube({0.22f+sx,0.00f+sy,-0.90f},{0.10f,0.04f,0.10f},hR*0.9f,hG*0.9f,hB*0.9f);
                        drawCamCube({0.58f+sx,0.00f+sy,-0.90f},{0.10f,0.04f,0.10f},hR*0.9f,hG*0.9f,hB*0.9f);
                    }else if(it.kind==TK_AXE){
                        drawCamCube({0.52f+sx,0.02f+sy,-0.90f},{0.14f,0.26f,0.07f},hR,hG,hB);
                    }else if(it.kind==TK_SHOVEL){
                        drawCamCube({0.40f+sx,0.03f+sy,-0.90f},{0.24f,0.055f,0.18f},hR,hG,hB);
                    }else{
                        drawCamCube({0.52f+sx,0.02f+sy,-0.90f},{0.22f,0.05f,0.07f},hR,hG,hB);
                    }
                }
            }else if(item>0&&ITEMS[item].blockID>0){
                const ItemDef& it=ITEMS[item];
                drawCamCube({0.40f+sx,-0.20f+sy,-0.92f},{0.22f,0.22f,0.22f},it.r,it.g,it.b);
            }
        }

        // ========================================================
        //  HUD
        // ========================================================
        glDisable(GL_DEPTH_TEST);
        glUniform1i(uUseTex,0);
        Mat4 hudProj=Mat4::ortho(0,(float)fbW,0,(float)fbH,-1,1);
        auto drawRect=[&](float x,float y,float w,float h,float r,float g,float b){
            Mat4 model=Mat4::trans(x,y,0)*Mat4::scal(w,h,1);
            glUniformMatrix4fv(uMVP,1,GL_FALSE,(hudProj*model).m);
            glUniformMatrix4fv(uModel,1,GL_FALSE,model.m);
            glUniform3f(uTint,r,g,b);
            glBindVertexArray(quadVAO);
            glDrawElements(GL_TRIANGLES,(GLsizei)quadIdxCount,GL_UNSIGNED_INT,0);
        };

        if(!craftingOpen&&!inventoryOpen){
            float cx=fbW*0.5f, cy=fbH*0.5f;
            drawRect(cx-1,cy-10,2,20,1,1,1);
            drawRect(cx-10,cy-1,20,2,1,1,1);
            for(int i=0;i<10;i++){
                int hp=player.health-i*2;
                drawRect(30+i*28,30,24,20, hp>0?0.9f:0.25f, hp>0?0.1f:0.05f, hp>0?0.1f:0.05f);
                int fd=player.hunger-i*2;
                drawRect(fbW-30-10*28+i*28+4,30,24,20, fd>0?0.85f:0.25f, fd>0?0.65f:0.18f, fd>0?0.2f:0.08f);
            }
            // 护甲指示
            for(int i=0;i<4;i++){
                int aid=player.armor[i];
                if(aid>0){
                    const ItemDef& it=ITEMS[aid];
                    drawRect(30+i*26,56,22,12,it.r,it.g,it.b);
                }else drawRect(30+i*26,56,22,12,0.16f,0.16f,0.16f);
            }
            float slotW=56,slotH=56,gap=6;
            float totalW=9*slotW+8*gap;
            float sx=(fbW-totalW)*0.5f, sy=12;
            for(int i=0;i<9;i++){
                float x=sx+i*(slotW+gap);
                drawRect(x,sy,slotW,slotH,0.15f,0.15f,0.15f);
                float br=i==player.selected?1.0f:0.4f;
                float bg=i==player.selected?0.9f:0.4f;
                float bb=i==player.selected?0.3f:0.4f;
                float t=3;
                drawRect(x,sy,slotW,t,br,bg,bb);
                drawRect(x,sy+slotH-t,slotW,t,br,bg,bb);
                drawRect(x,sy,t,slotH,br,bg,bb);
                drawRect(x+slotW-t,sy,t,slotH,br,bg,bb);
                int id=player.invItem[i], cnt=player.invCount[i];
                if(id>0&&cnt>0){
                    drawItemIcon(id,x+8,sy+8,slotW-16,drawRect);
                    if(cnt>1){
                        char buf[16];
                        snprintf(buf,sizeof(buf),"%d",cnt);
                        float tpx=2.0f;
                        drawText(buf,x+slotW-6-strlen(buf)*6*tpx,sy+4,tpx,1,1,1,hudProj);
                    }
                }
            }
            if(hotbarNameTimer>0&&hotbarNameSlot>=0){
                int id=player.invItem[hotbarNameSlot];
                if(id>0&&player.invCount[hotbarNameSlot]>0){
                    const char* name=ITEMS[id].name;
                    float tpx=2.5f, textW=strlen(name)*6*tpx;
                    float tx=(fbW-textW)*0.5f, ty=sy+slotH+12;
                    drawRect(tx-10,ty-6,textW+20,7*tpx+12,0,0,0);
                    drawText(name,tx,ty,tpx,1,1,1,hudProj);
                }
            }
            // 快捷合成提示
            drawRect(30,100,10,10,countItem(I_LOG)>=1?0.3f:0.12f,countItem(I_LOG)>=1?0.9f:0.25f,0.3f);
            drawRect(30,116,10,10,countItem(I_PLANK)>=2?0.3f:0.12f,countItem(I_PLANK)>=2?0.9f:0.25f,0.3f);
            drawRect(30,132,10,10,countItem(I_PLANK)>=4?0.3f:0.12f,countItem(I_PLANK)>=4?0.9f:0.25f,0.3f);
        }

        if(inventoryOpen){
            drawRect(0,0,(float)fbW,(float)fbH,0,0,0);
            float gridW=INV_COLS*INV_SLOT+(INV_COLS-1)*INV_GAP;
            float panelW=gridW+2*INV_PAD;
            float panelH=2*INV_PAD+4*INV_SLOT+2*INV_GAP+INV_EXTRA_GAP;
            float panelX=(fbW-panelW)*0.5f, panelY=(fbH-panelH)*0.5f;
            drawRect(panelX,panelY,panelW,panelH,0.25f,0.20f,0.15f);
            drawText("Inventory",panelX+INV_PAD,panelY+panelH-INV_PAD+4,2.5f,1.0f,0.9f,0.7f,hudProj);
            drawText("Right-click armor to equip",panelX+INV_PAD,panelY+panelH-INV_PAD+28,1.4f,0.8f,0.8f,0.8f,hudProj);
            for(int i=0;i<36;i++){
                float x=slots[i].x,y=slots[i].y,s=slots[i].size;
                drawRect(x,y,s,s,0.12f,0.12f,0.12f);
                bool sel=(slots[i].index<9&&slots[i].index==player.selected);
                float br=sel?1.0f:0.4f,bg=sel?0.9f:0.4f,bb=sel?0.3f:0.4f;
                float t=3;
                drawRect(x,y,s,t,br,bg,bb); drawRect(x,y+s-t,s,t,br,bg,bb);
                drawRect(x,y,t,s,br,bg,bb); drawRect(x+s-t,y,t,s,br,bg,bb);
                int id=player.invItem[slots[i].index], cnt=player.invCount[slots[i].index];
                if(id>0&&cnt>0){
                    drawItemIcon(id,x+8,y+8,s-16,drawRect);
                    if(cnt>1){
                        char buf[16];
                        snprintf(buf,sizeof(buf),"%d",cnt);
                        float tpx=2.0f;
                        drawText(buf,x+s-6-strlen(buf)*6*tpx,y+4,tpx,1,1,1,hudProj);
                    }
                }
            }
            for(int i=0;i<4;i++){
                float x=panelX+panelW-INV_PAD-4*26+i*26, y=panelY+INV_PAD;
                int aid=player.armor[i];
                drawRect(x,y,22,22,0.12f,0.12f,0.12f);
                if(aid>0){ const ItemDef& it=ITEMS[aid]; drawRect(x+3,y+3,16,16,it.r,it.g,it.b); }
            }
            int hovered=-1;
            for(int i=0;i<36;i++)
                if(mouseFbX>=slots[i].x&&mouseFbX<slots[i].x+slots[i].size&&
                   mouseFbY>=slots[i].y&&mouseFbY<slots[i].y+slots[i].size){ hovered=slots[i].index; break; }
            if(hovered>=0){
                int id=player.invItem[hovered];
                if(id>0&&player.invCount[hovered]>0){
                    const char* name=ITEMS[id].name;
                    float tpx=2.0f, tw=strlen(name)*6*tpx, th=7*tpx;
                    float tx=mouseFbX+15, ty=mouseFbY+15;
                    if(tx+tw+16>fbW) tx=mouseFbX-tw-25;
                    if(ty+th+12>fbH) ty=mouseFbY-th-20;
                    drawRect(tx-6,ty-6,tw+12,th+12,0,0,0);
                    drawRect(tx-6,ty-6,tw+12,2,0.6f,0.6f,0.6f);
                    drawRect(tx-6,ty+th+4,tw+12,2,0.6f,0.6f,0.6f);
                    drawRect(tx-6,ty-6,2,th+12,0.6f,0.6f,0.6f);
                    drawRect(tx+tw+4,ty-6,2,th+12,0.6f,0.6f,0.6f);
                    drawText(name,tx,ty,tpx,1,1,1,hudProj);
                }
            }
            if(cursorItem>0&&cursorCount>0){
                drawItemIcon(cursorItem,mouseFbX-20,mouseFbY-20,40,drawRect);
                if(cursorCount>1){
                    char buf[16]; snprintf(buf,sizeof(buf),"%d",cursorCount);
                    drawText(buf,mouseFbX+8,mouseFbY-8-14,2.0f,1,1,1,hudProj);
                }
            }
            const char* hint="E / ESC to close";
            drawText(hint,(fbW-strlen(hint)*12)*0.5f,30,2.0f,0.8f,0.8f,0.8f,hudProj);
        }

        if(craftingOpen){
            drawRect(0,0,(float)fbW,(float)fbH,0.12f,0.08f,0.05f);
            int pages=(int)((recipes.size()+5)/6);
            char title[64];
            snprintf(title,sizeof(title),"Crafting Page %d/%d",craftPage+1,pages);
            float tpxT=2.6f, tw=strlen(title)*6*tpxT;
            drawText(title,(fbW-tw)*0.5f,fbH-70,tpxT,1,0.95f,0.8f,hudProj);

            float cardW=200,cardH=190,gapX=26,gapY=24;
            float totalW=3*cardW+2*gapX, totalH=2*cardH+gapY;
            float startX=(fbW-totalW)*0.5f, startY=(fbH-totalH)*0.5f-10;
            for(int i=0;i<6;i++){
                int ri=craftPage*6+i;
                float x=startX+(i%3)*(cardW+gapX);
                float y=startY+(i/3)*(cardH+gapY);
                bool has=ri<(int)recipes.size();
                bool can=has&&canCraft(recipes[ri]);
                float bg=can?0.28f:(has?0.14f:0.08f);
                drawRect(x,y,cardW,cardH,bg,bg*0.85f,bg*0.7f);
                float t=4;
                float br=can?1.0f:0.4f, bc=can?0.9f:0.3f;
                drawRect(x,y,cardW,t,br,bc,0.2f);
                drawRect(x,y+cardH-t,cardW,t,br,bc,0.2f);
                drawRect(x,y,t,cardH,br,bc,0.2f);
                drawRect(x+cardW-t,y,t,cardH,br,bc,0.2f);
                char keyBuf[8];
                snprintf(keyBuf,sizeof(keyBuf),"%d",i+1);
                drawText(keyBuf,x+10,y+cardH-34,2.0f,1,0.9f,0.3f,hudProj);
                if(!has) continue;
                Recipe& r=recipes[ri];
                drawItemIcon(r.result,x+cardW*0.5f-34,y+28,68,drawRect);
                float npx=1.35f;
                drawText(ITEMS[r.result].name,x+(cardW-strlen(ITEMS[r.result].name)*6*npx)*0.5f,y+cardH-62,npx,1,1,1,hudProj);
                char need[80];
                need[0]=0;
                for(size_t k=0;k<r.need.size();k++){
                    char part[40];
                    snprintf(part,sizeof(part),"%d %s%s",r.need[k].second,ITEMS[r.need[k].first].name,k+1<r.need.size()?", ":"");
                    strcat(need,part);
                }
                float n2=1.0f;
                if(strlen(need)*6*n2>cardW-16) n2=0.85f;
                drawText(need,x+8,y+cardH-86,n2,can?0.75f:0.55f,can?0.85f:0.55f,0.55f,hudProj);
            }
            const char* hint="1-6 craft   Z/X page   ESC close";
            drawText(hint,(fbW-strlen(hint)*12)*0.5f,40,2.0f,0.9f,0.9f,0.9f,hudProj);
            const char* hint2="Right-click armor in inventory to equip";
            drawText(hint2,(fbW-strlen(hint2)*12)*0.5f,16,2.0f,0.7f,0.7f,0.7f,hudProj);
        }

        if(player.dead){
            drawRect(0,0,(float)fbW,(float)fbH,0.4f,0.05f,0.05f);
            const char* msg="You died - press R to respawn";
            drawText(msg,(fbW-strlen(msg)*15)*0.5f,fbH*0.5f,2.5f,1,1,1,hudProj);
            static bool prevR=false;
            bool rNow=keys[GLFW_KEY_R];
            if(rNow&&!prevR){
                initPlayer();
                entities.clear();
                for(int i=0;i<3;i++) spawnNear(player.pos,E_ZOMBIE);
                for(int i=0;i<10;i++) spawnNear(player.pos,(EntityKind)(i%4+1));
            }
            prevR=rNow;
        }

        glEnable(GL_DEPTH_TEST);
        glfwSwapBuffers(win);
        mouseLeftPrev=mouseLeft;
        mouseRightPrev=mouseRight;

        fpsCount++;
        fpsTimer+=dt;
        if(fpsTimer>=1.0){
            char title[220];
            int animals=0,zombies=0;
            for(auto& e:entities){ if(e.kind==E_ZOMBIE) zombies++; else animals++; }
            snprintf(title,sizeof(title),
                     "VoxelCraft | HP:%d Food:%d Animals:%d Zombies:%d Chunks:%zu | E=Inv C/V/T=Craft F=Eat | FPS:%.0f",
                     player.health,player.hunger,animals,zombies,chunks.size(),fpsCount/fpsTimer);
            glfwSetWindowTitle(win,title);
            fpsTimer=0; fpsCount=0;
        }
    }

    for(auto& kv:chunks) disposeChunk(kv.second);
    chunks.clear();
    glfwDestroyWindow(win);
    glfwTerminate();
    return 0;
}
