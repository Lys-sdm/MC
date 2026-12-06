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

// 图集尾部的 4 格留给方块破坏裂纹（物品图标最大占用到 59 格）
const int T_CRACK0 = 60;
inline int crackTile(int stage){ return T_CRACK0 + stage; }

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

// 前 NUM_TILES 个给方块，后面 46 个给物品（物品 ID 1..46）
inline int itemTile(int id){ return NUM_TILES + id - 1; }
void buildItemTiles();
void buildCrackTiles();

inline uint32_t hash2i(int x,int y){
    uint32_t h=(uint32_t)x*374761343u + (uint32_t)y*668265263u;
    h ^= h>>13; h *= 1274126177u; h ^= h>>16;
    return h;
}
inline uint32_t hash3i(int x,int y,int z){ return hash2i(hash2i(x,y)^(uint32_t)z*2246822519u, z); }
inline int noise(int x,int y,int s){ return (int)(hash3i(x,y,s)&15)-8; }

inline void atlasPixelA(int tile,int x,int y,int r,int g,int b,int a){
    if(x<0||x>=TILE_PX||y<0||y>=TILE_PX) return;
    int ox=(tile%ATLAS_TILES)*TILE_PX, oy=(tile/ATLAS_TILES)*TILE_PX;
    uint8_t* p=&g_atlas[((oy+y)*ATLAS_PX + ox+x)*4];
    p[0]=(uint8_t)cl255(r); p[1]=(uint8_t)cl255(g); p[2]=(uint8_t)cl255(b); p[3]=(uint8_t)a;
}
inline void atlasPixel(int tile,int x,int y,int r,int g,int b){ atlasPixelA(tile,x,y,r,g,b,255); }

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
    buildItemTiles();
    buildCrackTiles();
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

// 每个物品都有可读名称（这里统一取用，空名称兜底）
inline const char* itemName(int id){
    if(id>0&&id<NUM_ITEMS&&ITEMS[id].name&&ITEMS[id].name[0]) return ITEMS[id].name;
    return "Unknown Item";
}

// 持续挖掘状态
struct BreakState {
    bool active=false;
    int x=0,y=0,z=0;
    uint8_t block=0;
    float progress=0;
};
BreakState breaking;
inline void resetBreaking(){ breaking.active=false; breaking.progress=0; }

inline float blockHardness(uint8_t b){
    switch(b){
        case B_LEAVES: case B_PLANK: return 0.35f;
        case B_DIRT: case B_GRASS: case B_SAND: case B_FARMLAND: return 0.45f;
        case B_LOG: case B_TABLE: return 0.90f;
        case B_STONE: return 2.20f;
        case B_IRON_ORE: return 3.00f;
        default: return 0.5f;
    }
}
// 石质与铁矿必须用镐，铁矿至少石镐
inline bool canMineBlock(uint8_t b,int kind,int tier){
    if(b==B_STONE||b==B_IRON_ORE){
        if(kind!=TK_PICK) return false;
        if(b==B_IRON_ORE&&tier<1) return false;
    }
    return true;
}
inline float breakSeconds(uint8_t b,int kind,int tier){
    bool right=false;
    if(b==B_LOG||b==B_PLANK||b==B_TABLE) right=(kind==TK_AXE);
    else if(b==B_STONE||b==B_IRON_ORE) right=(kind==TK_PICK);
    else if(b==B_GRASS||b==B_DIRT||b==B_SAND||b==B_FARMLAND) right=(kind==TK_SHOVEL);
    float mul=1.0f;
    if(right) mul=0.40f+(tier>=0?0.12f*tier:0.0f);
    else if(kind!=TK_NONE) mul=1.35f;
    return std::max(0.12f,blockHardness(b)*mul);
}

// 为每件物品绘制 16x16 像素图标（背景透明）
void buildItemTiles(){
    for(int t=NUM_TILES;t<ATLAS_TILES*ATLAS_TILES;t++)
    for(int y=0;y<TILE_PX;y++)
    for(int x=0;x<TILE_PX;x++) atlasPixelA(t,x,y,0,0,0,0);

    auto px=[&](int t,int x,int y,int r,int g,int b){ atlasPixelA(t,x,y,r,g,b,255); };
    auto rect=[&](int t,int x,int y,int w,int h,int r,int g,int b){
        for(int yy=y;yy<y+h;yy++) for(int xx=x;xx<x+w;xx++) px(t,xx,yy,r,g,b);
    };

    for(int id=1;id<NUM_ITEMS;id++){
        int t=itemTile(id);
        const ItemDef& it=ITEMS[id];
        int cr=(int)(it.r*255), cg=(int)(it.g*255), cb=(int)(it.b*255);

        if(it.blockID>0){
            int src=BLOCKS[it.blockID].tile[0];
            // 功能方块（工作台）图标使用纯黑背景，避免纹理底色过淡看不清
            bool func=(it.blockID==B_TABLE);
            if(func)
                for(int y=0;y<TILE_PX;y++) for(int x=0;x<TILE_PX;x++) atlasPixelA(t,x,y,0,0,0,255);
            for(int y=0;y<TILE_PX;y++) for(int x=0;x<TILE_PX;x++){
                if(func && (x<1||y<1||x>=TILE_PX-1||y>=TILE_PX-1)) continue;
                int ix=func?(x-1):x, iy=func?(y-1):y;
                if(func){ ix=ix*TILE_PX/(TILE_PX-2); iy=iy*TILE_PX/(TILE_PX-2); }
                int sx=(src%ATLAS_TILES)*TILE_PX+ix, sy=(src/ATLAS_TILES)*TILE_PX+iy;
                int dx=(t%ATLAS_TILES)*TILE_PX+x, dy=(t/ATLAS_TILES)*TILE_PX+y;
                for(int c=0;c<4;c++) g_atlas[(dy*ATLAS_PX+dx)*4+c]=g_atlas[(sy*ATLAS_PX+sx)*4+c];
            }
            continue;
        }

        if(it.kind>=TK_PICK && it.kind<=TK_HOE){
            if(it.kind==TK_SWORD){
                rect(t,7,2,2,4,112,74,38);
                rect(t,5,5,6,2,96,62,32);
                rect(t,7,7,2,7,cr,cg,cb);
                rect(t,7,14,2,1,cr,cg,cb);
            }else{
                for(int i=0;i<10;i++) rect(t,2+i,13-i,2,2,112,74,38);
                if(it.kind==TK_PICK){
                    rect(t,5,10,2,3,cr,cg,cb);
                    rect(t,13,10,2,3,cr,cg,cb);
                    rect(t,5,12,10,2,cr,cg,cb);
                }else if(it.kind==TK_AXE){
                    rect(t,9,8,5,5,cr,cg,cb);
                    rect(t,11,12,3,2,cr,cg,cb);
                }else if(it.kind==TK_SHOVEL){
                    rect(t,8,11,6,3,cr,cg,cb);
                }else{
                    rect(t,9,11,6,2,cr,cg,cb);
                    rect(t,13,10,2,2,cr,cg,cb);
                }
            }
            continue;
        }

        if(it.kind==TK_ARMOR){
            int slot=armorSlot(id);
            if(slot==0){
                rect(t,3,7,10,5,cr,cg,cb);
                rect(t,4,12,8,2,cr,cg,cb);
                rect(t,2,6,12,2,cr,cg,cb);
                rect(t,5,13,6,1,cr,cg,cb);
            }else if(slot==1){
                rect(t,4,5,8,9,cr,cg,cb);
                rect(t,2,11,3,5,cr,cg,cb);
                rect(t,11,11,3,5,cr,cg,cb);
            }else if(slot==2){
                rect(t,4,3,3,11,cr,cg,cb);
                rect(t,9,3,3,11,cr,cg,cb);
                rect(t,4,13,8,2,cr,cg,cb);
            }else{
                rect(t,3,3,4,7,cr,cg,cb);
                rect(t,9,3,4,7,cr,cg,cb);
                rect(t,2,3,5,2,cr,cg,cb);
                rect(t,9,3,5,2,cr,cg,cb);
            }
            continue;
        }

        if(id==I_STICK){
            for(int i=0;i<12;i++) rect(t,2+i,13-i,2,2,132,96,50);
        }else if(id==I_APPLE){
            for(int y=2;y<=12;y++) for(int x=2;x<=13;x++){
                float dx=(x-7.5f)/5.5f, dy=(y-7.0f)/5.0f;
                if(dx*dx+dy*dy<=1.0f) px(t,x,y,220+(noise(x,y,3)>0?20:-20),40,40);
            }
            rect(t,9,12,3,1,60,130,45);
        }else if(id==I_IRON_INGOT){
            rect(t,3,5,10,6,205,210,216);
            rect(t,4,11,8,1,160,166,172);
            rect(t,5,4,6,1,235,240,245);
        }else if(id==I_LEATHER){
            for(int y=3;y<=12;y++) for(int x=3;x<=12;x++)
                if((hash2i(x,y)%9)!=0) px(t,x,y,150+(noise(x,y,5)>0?15:-15),98,52);
        }else if(id==I_WOOL){
            rect(t,2,3,12,10,232,232,228);
            for(int i=2;i<=13;i++){
                if(i%3==0){ px(t,i,2,245,245,240); px(t,i,14,210,210,205); }
            }
        }else if(id==I_FEATHER){
            for(int i=0;i<13;i++) px(t,2+i,2+i,225,225,218);
            for(int i=1;i<10;i++){ px(t,3+i,2+i,240,240,235); px(t,2+i,3+i,240,240,235); }
        }else{
            // 生肉
            for(int y=4;y<=11;y++) for(int x=3;x<=12;x++){
                float dx=(x-7.5f)/4.5f, dy=(y-7.5f)/3.8f;
                if(dx*dx+dy*dy<=1.0f) px(t,x,y,cr,cg,cb);
            }
            rect(t,5,3,6,2,238,225,205);
        }
    }
}

// 4 级破坏裂纹：透明背景 + 深色裂缝，挖掘进度越高裂缝越多
void buildCrackTiles(){
    for(int s=0;s<4;s++){
        int t=crackTile(s);
        for(int y=0;y<TILE_PX;y++) for(int x=0;x<TILE_PX;x++) atlasPixelA(t,x,y,0,0,0,0);
        int segs=3+s*4;
        for(int k=0;k<segs;k++){
            uint32_t h=hash2i(k*13+s*7, 91);
            int x=(int)(h%13)+1, y=(int)((h>>8)%13)+1;
            int len=2+(int)((h>>16)%4);
            int dx=((h>>20)&1)?1:-1, dy=((h>>22)&1)?1:-1;
            for(int i=0;i<len;i++){
                int cx=x+i*dx, cy=y+i*dy;
                atlasPixelA(t,cx,cy,28,28,28,255);
                atlasPixelA(t,cx+dx,cy,95,95,95,255);
            }
        }
    }
}

struct Recipe {
    int result, count;
    std::string rows[3];
    int w=0, h=0;
    bool shapeless=false;
    std::vector<std::pair<char,int>> keys;
    std::vector<std::pair<int,int>> loose;
};
std::vector<Recipe> recipes;

void addShaped(int result,int count,std::initializer_list<const char*> shape,std::initializer_list<std::pair<char,int>> keys){
    Recipe r{};
    r.result=result; r.count=count;
    int i=0;
    for(const char* s:shape){ r.rows[i++]=s; r.w=std::max(r.w,(int)strlen(s)); }
    r.h=i;
    // 裁掉全空的边框，否则带尾部空格的图形（斧/锄等）永远匹配不上
    int minX=99,maxX=-1,minY=99,maxY=-1;
    for(int y=0;y<r.h;y++) for(int x=0;x<r.w;x++)
        if(r.rows[y][x]!=' '){
            minX=std::min(minX,x); maxX=std::max(maxX,x);
            minY=std::min(minY,y); maxY=std::max(maxY,y);
        }
    if(maxX<0) return;
    std::string trimmed[3];
    for(int y=minY;y<=maxY;y++) trimmed[y-minY]=r.rows[y].substr(minX,maxX-minX+1);
    for(int y=0;y<3;y++) r.rows[y]=trimmed[y];
    r.w=maxX-minX+1; r.h=maxY-minY+1;
    for(auto& k:keys) r.keys.push_back(k);
    recipes.push_back(r);
}
void addShapeless(int result,int count,std::initializer_list<std::pair<int,int>> items){
    Recipe r{};
    r.result=result; r.count=count; r.shapeless=true;
    for(auto& it:items) r.loose.push_back(it);
    recipes.push_back(r);
}
void initRecipes(){
    // 无序：任意位置放 1 个原木 -> 4 木板
    addShapeless(I_PLANK,4,{{I_LOG,1}});
    // 有序：2 个木板竖着放 -> 4 木棍（2x2 和 3x3 都能做）
    addShaped(I_STICK,4,{"P","P"},{{'P',I_PLANK}});
    addShaped(I_TABLE,1,{"PP","PP"},{{'P',I_PLANK}});
    addShapeless(I_IRON_INGOT,1,{{I_IRON_ORE,3}});

    struct TierRecipe { int mat,pick,sword,axe,shovel,hoe,helmet,chest,legs,boots; };
    TierRecipe tr[] = {
        {I_PLANK,I_WOOD_PICK,I_WOOD_SWORD,I_WOOD_AXE,I_WOOD_SHOVEL,I_WOOD_HOE,I_WOOD_HELMET,I_WOOD_CHEST,I_WOOD_LEGS,I_WOOD_BOOTS},
        {I_STONE,I_STONE_PICK,I_STONE_SWORD,I_STONE_AXE,I_STONE_SHOVEL,I_STONE_HOE,I_STONE_HELMET,I_STONE_CHEST,I_STONE_LEGS,I_STONE_BOOTS},
        {I_IRON_INGOT,I_IRON_PICK,I_IRON_SWORD,I_IRON_AXE,I_IRON_SHOVEL,I_IRON_HOE,I_IRON_HELMET,I_IRON_CHEST,I_IRON_LEGS,I_IRON_BOOTS}
    };
    for(const TierRecipe& t:tr){
        addShaped(t.pick,   1,{"MMM"," S "," S "},{{'M',t.mat},{'S',I_STICK}});
        addShaped(t.sword,  1,{" M "," M "," S "},{{'M',t.mat},{'S',I_STICK}});
        addShaped(t.axe,    1,{"MM ","MS "," S "},{{'M',t.mat},{'S',I_STICK}});
        addShaped(t.shovel, 1,{" M "," S "," S "},{{'M',t.mat},{'S',I_STICK}});
        addShaped(t.hoe,    1,{"MM "," S "," S "},{{'M',t.mat},{'S',I_STICK}});
        addShaped(t.helmet, 1,{"MMM","M M"},{{'M',t.mat}});
        addShaped(t.chest,  1,{"M M","MMM","MMM"},{{'M',t.mat}});
        addShaped(t.legs,   1,{"MMM","M M","M M"},{{'M',t.mat}});
        addShaped(t.boots,  1,{"M M","M M"},{{'M',t.mat}});
    }
}

// 合成网格状态：背包 2x2 使用索引 0,1,3,4；工作台使用全部 9 格
struct CraftGrid { int item[9]={0}, count[9]={0}; };
CraftGrid invCraft, tableCraft;

struct CraftMatch { int recipe=-1; int result=0; int count=0; int used[9]={0}; };

CraftMatch matchRecipe(const CraftGrid& g,int gridSize){
    CraftMatch best{};
    for(int ri=0;ri<(int)recipes.size();ri++){
        const Recipe& r=recipes[ri];
        int used[9]={0};
        bool ok=false;
        if(r.shapeless){
            int needTotal=0;
            for(auto& n:r.loose) needTotal+=n.second;
            int haveTotal=0;
            for(int i=0;i<9;i++) if(g.item[i]>0) haveTotal+=std::min(g.count[i],1);
            if(haveTotal!=needTotal) continue;
            std::vector<std::pair<int,int>> left=r.loose;
            for(int i=0;i<9&&!left.empty();i++){
                if(g.item[i]<=0||g.count[i]<=0) continue;
                for(size_t k=0;k<left.size();k++){
                    if(left[k].first==g.item[i]&&left[k].second>0){
                        left[k].second--; used[i]=1;
                        if(left[k].second==0) left.erase(left.begin()+k);
                        break;
                    }
                }
            }
            ok=left.empty();
        }else{
            if(r.w>gridSize||r.h>gridSize) continue;
            int minX=3,maxX=-1,minY=3,maxY=-1;
            for(int y=0;y<3;y++) for(int x=0;x<3;x++){
                if(g.item[y*3+x]>0&&g.count[y*3+x]>0){
                    minX=std::min(minX,x); maxX=std::max(maxX,x);
                    minY=std::min(minY,y); maxY=std::max(maxY,y);
                }
            }
            if(maxX<0) continue;
            for(int rot=0;rot<4&&!ok;rot++){
                int rw=(rot%2)?r.h:r.w, rh=(rot%2)?r.w:r.h;
                if(rw!=maxX-minX+1||rh!=maxY-minY+1) continue;
                bool good=true;
                int local[9]={0};
                for(int y=0;y<rh&&good;y++) for(int x=0;x<rw;x++){
                    char ch=' ';
                    if(rot==0) ch=r.rows[y][x];
                    else if(rot==1) ch=r.rows[r.h-1-x][y];
                    else if(rot==2) ch=r.rows[r.h-1-y][r.w-1-x];
                    else ch=r.rows[x][r.w-1-y];
                    int gi=(minY+y)*3+(minX+x);
                    if(ch==' '){ if(g.item[gi]>0&&g.count[gi]>0) good=false; }
                    else{
                        int want=0;
                        for(auto& k:r.keys) if(k.first==ch){ want=k.second; break; }
                        if(g.item[gi]!=want||g.count[gi]<=0){ good=false; break; }
                        local[gi]=1;
                    }
                    if(!good) break;
                }
                if(good){ ok=true; for(int i=0;i<9;i++) used[i]=local[i]; }
            }
        }
        if(ok){ best.recipe=ri; best.result=r.result; best.count=r.count; for(int i=0;i<9;i++) best.used[i]=used[i]; break; }
    }
    return best;
}

CraftGrid& activeGrid(bool table){ return table?tableCraft:invCraft; }
CraftMatch currentMatch(bool table){ return matchRecipe(activeGrid(table),table?9:4); }

void consumeGrid(CraftGrid& g,const int used[9]){
    for(int i=0;i<9;i++) if(used[i]){
        g.count[i]--;
        if(g.count[i]<=0){ g.item[i]=0; g.count[i]=0; }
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
// 与单位立方体相同的 24 顶点，但每个面使用指定方块的图集 UV（手持方块 / 裂纹覆盖层）
void buildTiledCube(std::vector<Vertex>& v,uint8_t block,int tileOverride=-1){
    v.clear(); v.reserve(24);
    for(int f=0;f<6;f++){
        int tile=(tileOverride>=0)?tileOverride:BLOCKS[block].tile[f];
        float shade=(f==2)?1.0f:((f==3)?0.55f:0.82f);
        for(int i=0;i<4;i++){
            Vertex vv;
            vv.x=(float)FACES[f][i][0]; vv.y=(float)FACES[f][i][1]; vv.z=(float)FACES[f][i][2];
            vv.nx=FN[f][0]; vv.ny=FN[f][1]; vv.nz=FN[f][2];
            vv.r=shade; vv.g=shade; vv.b=shade;
            tileUV(tile,i,vv.u,vv.v);
            v.push_back(vv);
        }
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
uniform int uUnlit;
uniform sampler2D uTex;
out vec4 FragColor;
void main(){
    vec3 N = normalize(vNormal);
    vec3 L = normalize(vec3(0.4,0.9,0.3));
    float diff = max(dot(N,L),0.0);
    vec3 col = (uUnlit==1) ? vColor : vColor * (0.45 + diff*0.65);
    if (uUseTex == 1) {
        vec4 texel = texture(uTex, vUV);
        if (texel.a < 0.5) discard;
        col *= texel.rgb;
    }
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
GLint uMVP,uModel,uTint,uEye,uUseFog,uUseTex,uUnlit,uTex;
GLuint cubeVAO,cubeVBO,cubeEBO;
GLuint heldCubeVAO,heldCubeVBO;  // 手持方块：按方块各面贴图，逐帧更新 UV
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

// 输出槽缓存：放好材料后显示产物，取走时才消耗材料（与原版一致）
int craftOutItem[2]={0,0}, craftOutCount[2]={0,0};
bool craftOutConsumed[2]={false,false};

void resetOutput(bool table){
    int ti=table?1:0;
    craftOutItem[ti]=0; craftOutCount[ti]=0; craftOutConsumed[ti]=false;
}
void refreshOutput(bool table){
    int ti=table?1:0;
    if(craftOutConsumed[ti]){
        if(craftOutCount[ti]<=0) resetOutput(table);
        return;
    }
    CraftMatch m=currentMatch(table);
    if(m.recipe<0){ craftOutItem[ti]=0; craftOutCount[ti]=0; return; }
    if(craftOutItem[ti]!=m.result){ craftOutItem[ti]=m.result; craftOutCount[ti]=m.count; }
}

enum SlotType { SLOT_NONE=0, SLOT_INV, SLOT_CRAFT, SLOT_OUT, SLOT_ARMOR };

void clickSlot(SlotType type,int idx,bool right,bool shift,bool table){
    if(type==SLOT_OUT){
        int ti=table?1:0;
        refreshOutput(table);
        if(craftOutCount[ti]<=0) return;
        int item=craftOutItem[ti];
        if(shift){
            for(int k=0;k<64;k++){
                refreshOutput(table);
                if(craftOutCount[ti]<=0) break;
                if(!addItem(craftOutItem[ti],craftOutCount[ti])) break;
                CraftGrid& g=activeGrid(table);
                CraftMatch m=currentMatch(table);
                if(!craftOutConsumed[ti]&&m.recipe>=0) consumeGrid(g,m.used);
                resetOutput(table);
            }
            return;
        }
        if(cursorItem!=0&&cursorItem!=item) return;
        int space=ITEMS[item].stackMax-(cursorItem==item?cursorCount:0);
        int n=std::min(right?1:craftOutCount[ti],space);
        if(n<=0) return;
        CraftGrid& g=activeGrid(table);
        CraftMatch m=currentMatch(table);
        if(!craftOutConsumed[ti]&&m.recipe>=0){ consumeGrid(g,m.used); craftOutConsumed[ti]=true; }
        cursorItem=item; cursorCount+=n; craftOutCount[ti]-=n;
        if(craftOutCount[ti]<=0) resetOutput(table);
        return;
    }
    if(type==SLOT_ARMOR){
        int& a=player.armor[idx];
        if(!right){
            if(cursorItem>0&&isArmor(cursorItem)&&armorSlot(cursorItem)==idx){
                int old=a; a=cursorItem;
                cursorItem=old; cursorCount=(old>0?1:0);
            }else if(cursorItem==0&&a>0){
                cursorItem=a; cursorCount=1; a=0;
            }
        }else{
            if(cursorItem==0&&a>0){ cursorItem=a; cursorCount=1; a=0; }
            else if(isArmor(cursorItem)&&armorSlot(cursorItem)==idx){
                int old=a; a=cursorItem; cursorItem=old; cursorCount=(old>0?1:0);
            }
        }
        return;
    }

    int* sItem=nullptr; int* sCount=nullptr;
    CraftGrid& g=activeGrid(table);
    if(type==SLOT_INV){ sItem=&player.invItem[idx]; sCount=&player.invCount[idx]; }
    else if(type==SLOT_CRAFT){ sItem=&g.item[idx]; sCount=&g.count[idx]; }
    else return;

    if(shift){
        if(type==SLOT_INV&&*sItem>0){
            for(int k=0;k<9;k++){
                if(!table&&!(k==0||k==1||k==3||k==4)) continue;
                if(g.item[k]==0||g.count[k]==0){
                    g.item[k]=*sItem; g.count[k]=*sCount;
                    *sItem=0; *sCount=0; break;
                }
            }
            resetOutput(table);
        }else if(type==SLOT_CRAFT&&*sItem>0){
            addItem(*sItem,*sCount); *sItem=0; *sCount=0;
            resetOutput(table);
        }
        return;
    }

    if(!right){
        if(cursorItem==0){
            if(*sItem>0&&*sCount>0){ cursorItem=*sItem; cursorCount=*sCount; *sItem=0; *sCount=0; }
        }else{
            if(*sItem==0||*sCount==0){ *sItem=cursorItem; *sCount=cursorCount; cursorItem=0; cursorCount=0; }
            else if(*sItem==cursorItem){
                int add=std::min(ITEMS[cursorItem].stackMax-*sCount,cursorCount);
                *sCount+=add; cursorCount-=add;
                if(cursorCount<=0){ cursorItem=0; cursorCount=0; }
            }else{ std::swap(*sItem,cursorItem); std::swap(*sCount,cursorCount); }
        }
    }else{
        if(cursorItem==0){
            if(*sItem>0&&*sCount>0){
                int half=(*sCount+1)/2;
                cursorItem=*sItem; cursorCount=half; *sCount-=half;
                if(*sCount<=0){ *sItem=0; *sCount=0; }
            }
        }else{
            if(*sItem==0||*sCount==0){ *sItem=cursorItem; *sCount=1; cursorCount--; if(cursorCount<=0){cursorItem=0;cursorCount=0;} }
            else if(*sItem==cursorItem&&*sCount<ITEMS[cursorItem].stackMax){ (*sCount)++; cursorCount--; if(cursorCount<=0){cursorItem=0;cursorCount=0;} }
        }
    }
    if(type==SLOT_CRAFT) resetOutput(table);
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
    for(int i=0;i<9;i++){ invCraft.item[i]=0; invCraft.count[i]=0; tableCraft.item[i]=0; tableCraft.count[i]=0; }
    for(int i=0;i<2;i++){ craftOutItem[i]=0; craftOutCount[i]=0; craftOutConsumed[i]=false; }
    addItem(I_LOG,8);
    addItem(I_TABLE,1);
}

// ============================================================
//  背包布局
// ============================================================
struct UISlots {
    float slot, armorSize;
    float inv[36][2];
    float craft[9][2];
    float out[2];
    float armor[4][2];
    float panelX,panelY,panelW,panelH;
    float arrowX,arrowY,arrowW;
    bool table;
};

UISlots computeUILayout(float fbW,float fbH,bool table){
    UISlots u{};
    u.table=table;
    float sc=std::min(1.0f,std::min((fbH-30.0f)/560.0f,(fbW-30.0f)/660.0f));
    if(sc<0.45f) sc=0.45f;
    u.slot=56.0f*sc;
    float gap=6.0f*sc, pad=22.0f*sc;
    int rows=table?3:2;
    float topH=rows*u.slot+(rows-1)*gap;
    float invH=3*u.slot+2*gap+gap+u.slot;
    u.panelW=9*u.slot+8*gap+2*pad;
    u.panelH=pad+topH+2*gap+invH+pad;
    u.panelX=(fbW-u.panelW)*0.5f;
    u.panelY=(fbH-u.panelH)*0.5f;
    float craftX=u.panelX+pad, craftY=u.panelY+pad;
    float craftW=(table?3:2)*u.slot+((table?3:2)-1)*gap;
    for(int i=0;i<9;i++){ u.craft[i][0]=0; u.craft[i][1]=0; }
    if(table){
        for(int r=0;r<3;r++) for(int c=0;c<3;c++){
            u.craft[r*3+c][0]=craftX+c*(u.slot+gap);
            u.craft[r*3+c][1]=craftY+r*(u.slot+gap);
        }
    }else{
        int map[4]={0,1,3,4};
        for(int r=0;r<2;r++) for(int c=0;c<2;c++){
            u.craft[map[r*2+c]][0]=craftX+c*(u.slot+gap);
            u.craft[map[r*2+c]][1]=craftY+r*(u.slot+gap);
        }
    }
    u.arrowX=craftX+craftW+gap*0.6f;
    u.arrowY=craftY+topH*0.5f;
    u.arrowW=gap*2.2f;
    u.out[0]=craftX+craftW+2*gap+u.arrowW;
    u.out[1]=craftY+(topH-u.slot)*0.5f;

    u.armorSize=20.0f*sc;
    for(int i=0;i<4;i++){
        u.armor[i][0]=u.panelX+u.panelW-pad-4*(u.armorSize+4*sc)+i*(u.armorSize+4*sc);
        u.armor[i][1]=u.panelY+pad;
    }

    float invX=u.panelX+pad, invY=u.panelY+pad+topH+2*gap;
    for(int r=0;r<3;r++) for(int c=0;c<9;c++){
        int idx=9+r*9+c;
        u.inv[idx][0]=invX+c*(u.slot+gap);
        u.inv[idx][1]=invY+r*(u.slot+gap);
    }
    float hotY=invY+3*u.slot+2*gap+gap;
    for(int c=0;c<9;c++){
        u.inv[c][0]=invX+c*(u.slot+gap);
        u.inv[c][1]=hotY;
    }
    return u;
}

SlotType hitUISlot(const UISlots& u,float mx,float my,bool table,int& idx){
    auto inside=[&](float x,float y,float s){ return mx>=x&&mx<x+s&&my>=y&&my<y+s; };
    int ti=table?1:0;
    if(inside(u.out[0],u.out[1],u.slot)){ idx=0; return SLOT_OUT; }
    for(int k=0;k<9;k++){
        if((!table)&&!(k==0||k==1||k==3||k==4)) continue;
        if(inside(u.craft[k][0],u.craft[k][1],u.slot)){ idx=k; return SLOT_CRAFT; }
    }
    for(int k=0;k<4;k++)
        if(inside(u.armor[k][0],u.armor[k][1],u.armorSize)){ idx=k; return SLOT_ARMOR; }
    for(int k=0;k<36;k++)
        if(inside(u.inv[k][0],u.inv[k][1],u.slot)){ idx=k; return SLOT_INV; }
    (void)ti;
    return SLOT_NONE;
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
    uUnlit=glGetUniformLocation(g_prog,"uUnlit");
    uTex=glGetUniformLocation(g_prog,"uTex");
    glUseProgram(g_prog);
    glActiveTexture(GL_TEXTURE0);
    glBindTexture(GL_TEXTURE_2D,g_texAtlas);
    glUniform1i(uTex,0);
    glUniform1i(uUnlit,0);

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
        glGenVertexArrays(1,&heldCubeVAO); glGenBuffers(1,&heldCubeVBO);
        setupStaticMesh(heldCubeVAO,heldCubeVBO,cubeEBO);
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
    int prevSelected=0;

    while(!glfwWindowShouldClose(win)){
        glfwPollEvents();
        double now=glfwGetTime();
        float dt=(float)(now-lastTime);
        lastTime=now;
        if(dt>0.1f) dt=0.1f;
        if(inventoryOpen||craftingOpen||player.dead) resetBreaking();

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
        UISlots ui=computeUILayout((float)fbW,(float)fbH,craftingOpen);
        if(inventoryOpen||craftingOpen){
            refreshOutput(craftingOpen);
            int idx=-1;
            SlotType st=hitUISlot(ui,mouseFbX,mouseFbY,craftingOpen,idx);
            bool shift=keys[GLFW_KEY_LEFT_SHIFT]||keys[GLFW_KEY_RIGHT_SHIFT];
            if(mouseLeft&&!mouseLeftPrev&&st!=SLOT_NONE) clickSlot(st,idx,false,shift,craftingOpen);
            if(mouseRight&&!mouseRightPrev&&st!=SLOT_NONE) clickSlot(st,idx,true,shift,craftingOpen);
            refreshOutput(craftingOpen);
        }else if(!player.dead){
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
                }else if(h.hit&&heldKind==TK_HOE&&(h.block==B_GRASS||h.block==B_DIRT)){
                    // 锄地仍是瞬时动作，不需要挖掘进度
                    setB(h.x,h.y,h.z,B_FARMLAND);
                    resetBreaking();
                }
            }
            // 方块不再瞬间破坏：按住左键持续挖掘同一格，累计到 1 才掉落
            if(mouseLeft&&!player.dead){
                RayHit bh=raycast(eye,fwd,5.0f,false);
                if(bh.hit&&bh.block!=B_AIR&&canMineBlock(bh.block,heldKind,heldTier)){
                    if(!breaking.active||breaking.x!=bh.x||breaking.y!=bh.y||breaking.z!=bh.z){
                        breaking.active=true;
                        breaking.x=bh.x; breaking.y=bh.y; breaking.z=bh.z;
                        breaking.block=bh.block; breaking.progress=0;
                    }
                    breaking.progress+=dt/breakSeconds(breaking.block,heldKind,heldTier);
                    if(breaking.progress>=1.0f){
                        uint8_t blk=breaking.block;
                        if(getB(bh.x,bh.y,bh.z)==blk){
                            setB(bh.x,bh.y,bh.z,B_AIR);
                            int drop=blockToItem(blk);
                            if(drop>0) addItem(drop,1);
                            if(blk==B_GRASS&&rand()%100<25) addItem(I_APPLE,1);
                        }
                        resetBreaking();
                    }
                }else resetBreaking();
            }else resetBreaking();

            if(mouseRight&&!mouseRightPrev){
                RayHit h=raycast(eye,fwd,5.0f,false);
                if(h.hit){
                    if(h.block==B_TABLE){
                        craftingOpen=true;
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

            static bool prevF=false;
            bool fNow=keys[GLFW_KEY_F];
            if(fNow&&!prevF&&player.hunger<20){
                int foods[]={I_APPLE,I_BEEF,I_PORK,I_MUTTON,I_CHICKEN_MEAT};
                for(int fd:foods) if(consumeItem(fd,1)){ player.hunger=std::min(20,player.hunger+6); break; }
            }
            prevF=fNow;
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
        glUniform1i(uUnlit,0);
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

        // 挖掘裂纹覆盖层：略微放大目标方块，只绘制透明裂纹图集上的深色像素
        if(breaking.active&&breaking.progress>0.02f&&
           getB(breaking.x,breaking.y,breaking.z)==breaking.block){
            static std::vector<Vertex> crackVerts;
            int stage=std::min(3,(int)(breaking.progress*4.0f));
            buildTiledCube(crackVerts,breaking.block,crackTile(stage));
            Mat4 model=Mat4::trans(breaking.x-0.006f,breaking.y-0.006f,breaking.z-0.006f)*
                       Mat4::scal(1.012f,1.012f,1.012f);
            glUniform1i(uUseFog,0); glUniform1i(uUseTex,1); glUniform1i(uUnlit,1);
            glUniformMatrix4fv(uMVP,1,GL_FALSE,(vp*model).m);
            glUniformMatrix4fv(uModel,1,GL_FALSE,model.m);
            glUniform3f(uTint,1,1,1);
            glBindVertexArray(heldCubeVAO);
            glBindBuffer(GL_ARRAY_BUFFER,heldCubeVBO);
            glBufferData(GL_ARRAY_BUFFER,crackVerts.size()*sizeof(Vertex),crackVerts.data(),GL_DYNAMIC_DRAW);
            glDrawElements(GL_TRIANGLES,(GLsizei)cubeIdxCount,GL_UNSIGNED_INT,0);
            glUniform1i(uUseTex,0); glUniform1i(uUnlit,0); glUniform1i(uUseFog,1);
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
            static std::vector<Vertex> heldVerts;
            auto drawHeldBlock=[&](Vec3 c,Vec3 s,uint8_t block){
                buildTiledCube(heldVerts,block);
                Mat4 model=Mat4::trans(c.x-s.x*0.5f,c.y-s.y*0.5f,c.z-s.z*0.5f)*Mat4::scal(s.x,s.y,s.z);
                glUniformMatrix4fv(uMVP,1,GL_FALSE,(proj*model).m);
                glUniformMatrix4fv(uModel,1,GL_FALSE,model.m);
                glUniform3f(uTint,1,1,1);
                glUniform1i(uUseTex,1);
                glActiveTexture(GL_TEXTURE0);
                glBindTexture(GL_TEXTURE_2D,g_texAtlas);
                glBindVertexArray(heldCubeVAO);
                glBindBuffer(GL_ARRAY_BUFFER,heldCubeVBO);
                glBufferData(GL_ARRAY_BUFFER,heldVerts.size()*sizeof(Vertex),heldVerts.data(),GL_DYNAMIC_DRAW);
                glDrawElements(GL_TRIANGLES,(GLsizei)cubeIdxCount,GL_UNSIGNED_INT,0);
                glUniform1i(uUseTex,0);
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
                // 手持方块使用与世界中相同的逐面纹理，不再是纯色方块
                drawHeldBlock({0.40f+sx,-0.20f+sy,-0.92f},{0.22f,0.22f,0.22f},(uint8_t)ITEMS[item].blockID);
            }
        }

        // ========================================================
        //  HUD
        // ========================================================
        glDisable(GL_DEPTH_TEST);
        glUniform1i(uUseTex,0);
        glUniform1i(uUnlit,1);
        Mat4 hudProj=Mat4::ortho(0,(float)fbW,0,(float)fbH,-1,1);
        auto drawRect=[&](float x,float y,float w,float h,float r,float g,float b){
            Mat4 model=Mat4::trans(x,y,0)*Mat4::scal(w,h,1);
            glUniformMatrix4fv(uMVP,1,GL_FALSE,(hudProj*model).m);
            glUniformMatrix4fv(uModel,1,GL_FALSE,model.m);
            glUniform3f(uTint,r,g,b);
            glBindVertexArray(quadVAO);
            glDrawElements(GL_TRIANGLES,(GLsizei)quadIdxCount,GL_UNSIGNED_INT,0);
        };
        static std::vector<Vertex> iconVerts;
        static std::vector<uint32_t> iconIdx={0,1,2,0,2,3};
        auto drawItemIcon=[&](int id,float x,float y,float s){
            if(id<=0||id>=NUM_ITEMS) return;
            int tile=itemTile(id);
            float tx=(float)(tile%ATLAS_TILES), ty=(float)(tile/ATLAS_TILES);
            float u0=(tx*TILE_PX+0.5f)/ATLAS_PX, u1=(tx*TILE_PX+TILE_PX-0.5f)/ATLAS_PX;
            float v0=(ty*TILE_PX+0.5f)/ATLAS_PX, v1=(ty*TILE_PX+TILE_PX-0.5f)/ATLAS_PX;
            iconVerts.clear();
            iconVerts.push_back({x,y,0, 0,0,1, 1,1,1, u0,v0});
            iconVerts.push_back({x+s,y,0, 0,0,1, 1,1,1, u1,v0});
            iconVerts.push_back({x+s,y+s,0, 0,0,1, 1,1,1, u1,v1});
            iconVerts.push_back({x,y+s,0, 0,0,1, 1,1,1, u0,v1});
            Mat4 model=Mat4::trans(x,y,0)*Mat4::scal(s,s,1);
            Mat4 idMat=Mat4::id();
            glUniformMatrix4fv(uMVP,1,GL_FALSE,(hudProj*model).m);
            glUniformMatrix4fv(uModel,1,GL_FALSE,idMat.m);
            glUniform3f(uTint,1,1,1);
            glUniform1i(uUseTex,1);
            glActiveTexture(GL_TEXTURE0);
            glBindTexture(GL_TEXTURE_2D,g_texAtlas);
            glBindVertexArray(textVAO);
            glBindBuffer(GL_ARRAY_BUFFER,textVBO);
            glBufferData(GL_ARRAY_BUFFER,iconVerts.size()*sizeof(Vertex),iconVerts.data(),GL_DYNAMIC_DRAW);
            glBindBuffer(GL_ELEMENT_ARRAY_BUFFER,textEBO);
            glBufferData(GL_ELEMENT_ARRAY_BUFFER,iconIdx.size()*sizeof(uint32_t),iconIdx.data(),GL_DYNAMIC_DRAW);
            glDrawElements(GL_TRIANGLES,6,GL_UNSIGNED_INT,0);
            glUniform1i(uUseTex,0);
        };
        auto drawSlotBox=[&](float x,float y,float s,bool selected){
            drawRect(x,y,s,s,0.12f,0.12f,0.12f);
            float t=std::max(2.0f,s*0.05f);
            float br=selected?1.0f:0.42f,bg=selected?0.9f:0.42f,bb=selected?0.32f:0.42f;
            drawRect(x,y,s,t,br,bg,bb); drawRect(x,y+s-t,s,t,br,bg,bb);
            drawRect(x,y,t,s,br,bg,bb); drawRect(x+s-t,y,t,s,br,bg,bb);
        };
        auto drawCount=[&](float x,float y,float s,int cnt){
            if(cnt<=1) return;
            char buf[16]; snprintf(buf,sizeof(buf),"%d",cnt);
            float tpx=std::min(2.0f,s/28.0f);
            drawText(buf,x+s-6-strlen(buf)*6*tpx,y+4,tpx,1,1,1,hudProj);
        };

        if(!craftingOpen&&!inventoryOpen){
            float cx=fbW*0.5f, cy=fbH*0.5f;
            drawRect(cx-1,cy-10,2,20,1,1,1);
            drawRect(cx-10,cy-1,20,2,1,1,1);
            if(breaking.active&&breaking.progress>0.0f){
                float bw=140,bh=10,bx=cx-bw*0.5f,by=cy+28;
                drawRect(bx-3,by-3,bw+6,bh+6,0,0,0);
                drawRect(bx,by,bw*std::min(1.0f,breaking.progress),bh,1.0f,0.72f,0.18f);
                const char* bn=BLOCKS[breaking.block].name;
                float npx=1.5f;
                drawText(bn,cx-strlen(bn)*6*npx*0.5f,by+bh+8,npx,1,1,1,hudProj);
            }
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
                    drawItemIcon(id,x+8,sy+8,slotW-16);
                    if(cnt>1){
                        char buf[16];
                        snprintf(buf,sizeof(buf),"%d",cnt);
                        float tpx=2.0f;
                        drawText(buf,x+slotW-6-strlen(buf)*6*tpx,sy+4,tpx,1,1,1,hudProj);
                    }
                }
            }
            // 选中的物品始终显示名称；切换快捷栏时再弹出一个较大的名称提示
            int curId=heldItem();
            if(curId>0){
                const char* name=itemName(curId);
                float tpx=1.7f, textW=strlen(name)*6*tpx;
                float tx=(fbW-textW)*0.5f, ty=sy+slotH+6;
                drawRect(tx-8,ty-5,textW+16,7*tpx+10,0,0,0);
                drawText(name,tx,ty,tpx,1,0.95f,0.8f,hudProj);
            }
            if(hotbarNameTimer>0&&hotbarNameSlot>=0){
                int id=player.invItem[hotbarNameSlot];
                if(id>0&&player.invCount[hotbarNameSlot]>0){
                    const char* name=itemName(id);
                    float tpx=2.5f, textW=strlen(name)*6*tpx;
                    float tx=(fbW-textW)*0.5f, ty=sy+slotH+36;
                    drawRect(tx-10,ty-6,textW+20,7*tpx+12,0,0,0);
                    drawText(name,tx,ty,tpx,1,1,1,hudProj);
                }
            }
        }

        if(inventoryOpen||craftingOpen){
            refreshOutput(craftingOpen);
            UISlots& u=ui;
            int ti=craftingOpen?1:0;
            CraftGrid& cg=activeGrid(craftingOpen);
            drawRect(0,0,(float)fbW,(float)fbH,0,0,0);
            // 功能界面（背包 / 工作台）使用纯黑背景，避免底色过淡
            drawRect(u.panelX,u.panelY,u.panelW,u.panelH,0,0,0);
            drawRect(u.panelX,u.panelY,u.panelW,3,0.45f,0.45f,0.45f);
            drawRect(u.panelX,u.panelY+u.panelH-3,u.panelW,3,0.45f,0.45f,0.45f);
            drawRect(u.panelX,u.panelY,3,u.panelH,0.45f,0.45f,0.45f);
            drawRect(u.panelX+u.panelW-3,u.panelY,3,u.panelH,0.45f,0.45f,0.45f);

            const char* title=craftingOpen?"Crafting Table":"Inventory";
            float titlePx=std::min(2.6f,u.slot/22.0f);
            float titleW=strlen(title)*6*titlePx;
            drawText(title,u.panelX+u.panelW-titleW-8*titlePx,u.panelY+u.panelH-11*titlePx-8,titlePx,1,0.95f,0.8f,hudProj);

            // 合成格
            for(int k=0;k<9;k++){
                if(!craftingOpen&&!(k==0||k==1||k==3||k==4)) continue;
                float x=u.craft[k][0], y=u.craft[k][1], s=u.slot;
                drawSlotBox(x,y,s,false);
                if(cg.item[k]>0&&cg.count[k]>0){
                    drawItemIcon(cg.item[k],x+4,y+4,s-8);
                    drawCount(x,y,s,cg.count[k]);
                }
            }
            // 箭头
            drawRect(u.arrowX,u.arrowY-u.slot*0.035f,u.arrowW,u.slot*0.07f,0.85f,0.85f,0.85f);
            drawRect(u.arrowX+u.arrowW-u.slot*0.12f,u.arrowY-u.slot*0.11f,u.slot*0.12f,u.slot*0.08f,0.85f,0.85f,0.85f);
            drawRect(u.arrowX+u.arrowW-u.slot*0.12f,u.arrowY+u.slot*0.03f,u.slot*0.12f,u.slot*0.08f,0.85f,0.85f,0.85f);
            // 输出格
            float ox=u.out[0], oy=u.out[1];
            drawSlotBox(ox,oy,u.slot,false);
            if(craftOutItem[ti]>0&&craftOutCount[ti]>0){
                drawItemIcon(craftOutItem[ti],ox+4,oy+4,u.slot-8);
                drawCount(ox,oy,u.slot,craftOutCount[ti]);
            }
            // 护甲格
            for(int k=0;k<4;k++){
                float x=u.armor[k][0], y=u.armor[k][1], s=u.armorSize;
                drawRect(x,y,s,s,0.12f,0.12f,0.12f);
                if(player.armor[k]>0) drawItemIcon(player.armor[k],x+1,y+1,s-2);
            }
            // 玩家物品栏
            for(int k=0;k<36;k++){
                float x=u.inv[k][0], y=u.inv[k][1], s=u.slot;
                drawSlotBox(x,y,s,k<9&&k==player.selected);
                int id=player.invItem[k], cnt=player.invCount[k];
                if(id>0&&cnt>0){ drawItemIcon(id,x+4,y+4,s-8); drawCount(x,y,s,cnt); }
            }

            // 悬浮提示
            int idx=-1;
            SlotType st=hitUISlot(u,mouseFbX,mouseFbY,craftingOpen,idx);
            int tip=SLOT_NONE;
            if(st==SLOT_INV) tip=player.invItem[idx];
            else if(st==SLOT_CRAFT) tip=cg.item[idx];
            else if(st==SLOT_OUT) tip=craftOutItem[ti];
            else if(st==SLOT_ARMOR) tip=player.armor[idx];
            if(tip>0&&tip<NUM_ITEMS){
                const char* name=itemName(tip);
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
            if(cursorItem>0&&cursorCount>0){
                drawItemIcon(cursorItem,mouseFbX-u.slot*0.35f,mouseFbY-u.slot*0.35f,u.slot*0.7f);
                if(cursorCount>1){
                    char buf[16]; snprintf(buf,sizeof(buf),"%d",cursorCount);
                    drawText(buf,mouseFbX+8,mouseFbY-u.slot*0.25f,2.0f,1,1,1,hudProj);
                }
                const char* name=itemName(cursorItem);
                float tpx=1.5f, tw=strlen(name)*6*tpx;
                float nx=std::min(mouseFbX+u.slot*0.4f,(float)fbW-tw-8);
                drawRect(nx-4,mouseFbY+u.slot*0.32f,tw+8,7*tpx+8,0,0,0);
                drawText(name,nx,mouseFbY+u.slot*0.32f+4,tpx,1,1,1,hudProj);
            }
            const char* hint=craftingOpen?"Shift-click quick move / craft - ESC close":"Shift-click quick move - E / ESC close";
            drawText(hint,(fbW-strlen(hint)*12)*0.5f,30,2.0f,0.8f,0.8f,0.8f,hudProj);
            const char* hint2="Left: take/place  Right: split one  Shift: quick move";
            drawText(hint2,(fbW-strlen(hint2)*12)*0.5f,12,2.0f,0.65f,0.65f,0.65f,hudProj);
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
                     "VoxelCraft | HP:%d Food:%d Animals:%d Zombies:%d Chunks:%zu | Hold LMB=mine E=Inv F=Eat | FPS:%.0f",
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
