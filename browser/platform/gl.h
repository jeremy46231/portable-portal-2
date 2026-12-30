#pragma once

// webgl 2 through emscripten's opengl es 3 headers, plus the desktop names that togl uses

#include <GLES3/gl3.h>
#include <GLES2/gl2ext.h>
#include <webgl/webgl2.h>
#include <stdarg.h>
#include <map>
#include <string>
#include <vector>

typedef unsigned int GLhandleARB;
typedef char GLcharARB;
typedef GLsizeiptr GLsizeiptrARB;
typedef double GLdouble;
typedef double GLclampd;
typedef float GLclampf;
#define APIENTRY

enum
{
	GL_ALPHA_TEST = 0x0BC0,
	GL_CLIP_PLANE0 = 0x3000,	// also the first clip distance
	GL_CLIP_PLANE1 = 0x3001,
	GL_FRAMEBUFFER_SRGB = 0x8DB9,
	GL_TEXTURE_1D = 0x0DE0,
	GL_SAMPLES_PASSED = 0x8914,
	GL_CLAMP_TO_BORDER = 0x812D,
	GL_TEXTURE_BORDER_COLOR = 0x1004,
	GL_TEXTURE_SRGB_DECODE = 0x8A48,
	GL_DECODE = 0x8A49,
	GL_CONTEXT_PROFILE_MASK = 0x9126,
	GL_CONTEXT_COMPATIBILITY_PROFILE_BIT = 2,
	GL_OBJECT_INFO_LOG_LENGTH = 0x8B84,
	GL_MULTISAMPLE = 0x809D,
	GL_BGR = 0x80E0,
	GL_BGRA = 0x80E1,
	GL_RGB4 = 0x804F,
	GL_RGB5 = 0x8050,
	GL_RGBA16 = 0x805B,
	GL_LUMINANCE8 = 0x8040,
	GL_LUMINANCE8_ALPHA8 = 0x8045,
	GL_ALPHA8 = 0x803C,
	GL_SRGB_UNSIZED = 0x8C40,
	GL_SLUMINANCE_ALPHA = 0x8C44,
	GL_SLUMINANCE8_ALPHA8 = 0x8C45,
	GL_SLUMINANCE = 0x8C46,
	GL_SLUMINANCE8 = 0x8C47,
	GL_UNSIGNED_SHORT_4_4_4_4_REV = 0x8365,
	GL_UNSIGNED_SHORT_1_5_5_5_REV = 0x8366,
	GL_UNSIGNED_INT_8_8_8_8_REV = 0x8367,
	GL_UNSIGNED_INT_10_10_10_2 = 0x8036,
};

// what the game asked for. totals grow for the whole run, the rest restarts with each report
struct GLStats_t
{
	int m_nFrames;
	int m_nDraws;
	int64_t m_nIndices;
	int m_nEncodingSwitches;
	int m_nShaderDecodes;
	double m_flWait;
	double m_flLongestFrame;
	int m_nShaders;
	int m_nCompiled;
	int m_nSkipped;					// draws left out because their program was not ready
	int m_nPrograms;
	double m_flPrograms;			// time that draws waited for programs
	double m_flLongestProgram;
	int64_t m_nTextureBytes;
	int64_t m_nBufferBytes;
};
extern GLStats_t g_GLStats;

// complain once about each thing that webgl cannot do
#define WARN_ONCE( ... ) do { static bool bDone; if ( !bDone ) { bDone = true; fprintf( stderr, "webgl: " __VA_ARGS__ ); fputc( '\n', stderr ); } } while ( 0 )

// glsl.cpp: rewrites the glsl 1.20 from togl's translator for webgl 2
struct Shader_t
{
	GLenum m_type;
	std::string m_source;
	std::string m_body;
	uint32_t m_varyings;			// which oT# it reads or writes
	uint32_t m_colors;				// which of the two vertex colors
	uint32_t m_samplers;			// which samplers it reads as color
	uint32_t m_shadowSamplers;
	uint8_t m_samplerTarget[16];	// index into g_TextureTargets for each sampler
	int m_nFloats;					// size of vc or pc
	int m_nBones;
	uint32_t m_bools;
	bool m_bInt0;
};

enum { TARGET_2D, TARGET_3D, TARGET_CUBE, TARGET_COUNT };
extern const GLenum g_TextureTargets[TARGET_COUNT];

void ParseShader( Shader_t &shader );
std::string VertexText( const Shader_t &vertex, const Shader_t &fragment );
// alphaFunc is GL_ALWAYS when the alpha test is off
std::string FragmentText( const Shader_t &fragment, GLenum alphaFunc );

// textures.cpp
struct Texture_t
{
	GLuint m_names[2];				// one for each encoding: 0 linear, 1 srgb. the second is made when it is needed
	GLenum m_target;
	bool m_bHasSRGB;				// the format that togl asked for is an srgb one
	bool m_bStoredSRGB;				// which of the two names holds the picture
	GLenum m_internal;				// the format that togl asked for
	bool m_bOpaque;					// no alpha channel, so alpha must stay 1
	bool m_bDepth;
	bool m_bDecode;
	GLint m_nMinFilter, m_nMagFilter, m_nCompare;
	int m_nWidth, m_nHeight;
	std::vector< std::pair< GLenum, GLint > > m_params;
	std::map< std::pair< GLenum, int >, int64_t > m_bytes;		// for the statistics, by face and level

	GLuint Name() const { return m_names[m_bStoredSRGB]; }
};

Texture_t *FindTexture( GLuint name );
Texture_t *BoundTexture( int unit, int target );
void BindReal( int unit, int target, GLuint name );
void BindForDraw( int unit, int target );
void DeleteReal( GLuint name );
void MakeMipmaps( GLuint name );
// draws a copy of the picture into the texture's other encoding, and makes that one current
void SwitchEncoding( Texture_t &texture, bool bKeepPicture );

// framebuffers.cpp
struct Attachment_t
{
	GLenum m_target;
	GLuint m_texture;
	GLint m_nLevel;
	GLuint m_real;					// what the real framebuffer has attached
};

struct Framebuffer_t
{
	GLuint m_name;
	Attachment_t m_attachments[6];	// 4 colors, depth, stencil
	uint32_t m_dirty;				// one bit for each attachment
	int m_nDrawBuffers;
	GLenum m_drawBuffers[4];
	bool m_bBuffersDirty;
};

Framebuffer_t &DrawFramebuffer();
// the texture behind the first color output, or null for the page itself
Texture_t *ColorTarget( Framebuffer_t &framebuffer );
void ApplyFramebuffer( GLenum target );
void ForgetTexture( GLuint name );
// after something else was bound
void ForgetRealFramebuffers();

// draw.cpp
struct State_t
{
	bool m_bAlphaTest, m_bSRGBWrite;
	GLenum m_alphaFunc;
	float m_flAlphaRef;
	bool m_bColorMask[4];
	float m_flClearColor[4];
	float m_flClip[2][4];
	bool m_bClip[2];
};
extern State_t g_State;
// what firefox lacks
extern bool g_bClipDistances, g_bParallelCompile, g_bShortTextures, g_bReadBack;
int ProgramsUnderway();
void Programs_FrameEnd( double budget );

// draws source over a rectangle of the bound draw framebuffer, with or without a change of encoding
enum CopyMode_t { COPY_RAW, COPY_TO_LINEAR, COPY_TO_SRGB };
void CopyRect( GLuint source, const float *pSourceRect, const int *pDestRect, bool bSmooth, CopyMode_t mode, bool bKeepAlpha );

// puts the average alpha of a picture, which its last level holds, into queries: each says whether one bit is set, and the
// highest bit means 1
enum { SHARE_BITS = 13 };
void DrawShare( GLuint picture, int level, GLuint buffer, const GLuint *pQueries = NULL );

// puts aside everything but the program's own settings, for a draw that togl did not ask for
void SuspendState();
void RestoreState();

// queries.cpp
// repeats an alpha tested draw where its pixels can be counted, if a query is waiting for a count
void CountPixels( GLenum mode, GLsizei count, GLenum type, const GLvoid *pIndices );
void Queries_FrameEnd();

// the functions that gl.cpp gives to togl
#define WEB( ret, name, args ) ret Web_##name args
WEB( void, glActiveTexture, ( GLenum unit ) );
WEB( void, glBindTexture, ( GLenum target, GLuint name ) );
WEB( void, glGenTextures, ( GLsizei count, GLuint *pNames ) );
WEB( void, glDeleteTextures, ( GLsizei count, const GLuint *pNames ) );
WEB( GLboolean, glIsTexture, ( GLuint name ) );
WEB( void, glPixelStorei, ( GLenum name, GLint value ) );
WEB( void, glTexParameteri, ( GLenum target, GLenum name, GLint value ) );
WEB( void, glTexParameterfv, ( GLenum target, GLenum name, const GLfloat *pValue ) );
WEB( void, glTexImage2D, ( GLenum target, GLint level, GLint internal, GLsizei width, GLsizei height, GLint border, GLenum format, GLenum type, const GLvoid *pData ) );
WEB( void, glTexSubImage2D, ( GLenum target, GLint level, GLint x, GLint y, GLsizei width, GLsizei height, GLenum format, GLenum type, const GLvoid *pData ) );
WEB( void, glTexImage3D, ( GLenum target, GLint level, GLint internal, GLsizei width, GLsizei height, GLsizei depth, GLint border, GLenum format, GLenum type, const GLvoid *pData ) );
WEB( void, glCompressedTexImage2D, ( GLenum target, GLint level, GLenum internal, GLsizei width, GLsizei height, GLint border, GLsizei size, const GLvoid *pData ) );
WEB( void, glGetTexImage, ( GLenum target, GLint level, GLenum format, GLenum type, GLvoid *pData ) );

WEB( void, glBindFramebuffer, ( GLenum target, GLuint name ) );
WEB( void, glGenFramebuffers, ( GLsizei count, GLuint *pNames ) );
WEB( void, glDeleteFramebuffers, ( GLsizei count, const GLuint *pNames ) );
WEB( GLenum, glCheckFramebufferStatus, ( GLenum target ) );
WEB( void, glFramebufferTexture2D, ( GLenum target, GLenum attachment, GLenum textureTarget, GLuint texture, GLint level ) );
WEB( void, glFramebufferTexture3D, ( GLenum target, GLenum attachment, GLenum textureTarget, GLuint texture, GLint level, GLint layer ) );
WEB( void, glFramebufferRenderbuffer, ( GLenum target, GLenum attachment, GLenum renderbufferTarget, GLuint renderbuffer ) );
WEB( void, glDrawBuffer, ( GLenum buffer ) );
WEB( void, glDrawBuffers, ( GLsizei count, const GLenum *pBuffers ) );
WEB( void, glReadBuffer, ( GLenum buffer ) );
WEB( void, glBlitFramebuffer, ( GLint sx0, GLint sy0, GLint sx1, GLint sy1, GLint dx0, GLint dy0, GLint dx1, GLint dy1, GLbitfield mask, GLenum filter ) );

WEB( GLhandleARB, glCreateShaderObjectARB, ( GLenum type ) );
WEB( void, glShaderSourceARB, ( GLhandleARB shader, GLsizei count, const GLcharARB **ppText, const GLint *pLengths ) );
WEB( void, glCompileShaderARB, ( GLhandleARB shader ) );
WEB( void, glDeleteShader, ( GLuint shader ) );
WEB( GLhandleARB, glCreateProgramObjectARB, () );
WEB( void, glDeleteObjectARB, ( GLhandleARB program ) );
WEB( void, glAttachObjectARB, ( GLhandleARB program, GLhandleARB shader ) );
WEB( void, glDetachObjectARB, ( GLhandleARB program, GLhandleARB shader ) );
WEB( void, glBindAttribLocationARB, ( GLhandleARB program, GLuint index, const GLcharARB *pName ) );
WEB( void, glLinkProgramARB, ( GLhandleARB program ) );
WEB( void, glGetObjectParameterivARB, ( GLhandleARB object, GLenum name, GLint *pValue ) );
WEB( void, glGetInfoLogARB, ( GLhandleARB object, GLsizei size, GLsizei *pLength, GLcharARB *pLog ) );
WEB( GLint, glGetUniformLocationARB, ( GLhandleARB program, const GLcharARB *pName ) );
WEB( void, glUseProgram, ( GLuint program ) );
WEB( void, glUniform4fv, ( GLint location, GLsizei count, const GLfloat *pValues ) );
WEB( void, glUniform1i, ( GLint location, GLint value ) );
WEB( void, glUniform1iARB, ( GLint location, GLint value ) );
WEB( void, glUniform1f, ( GLint location, GLfloat value ) );

WEB( void, glBindBufferARB, ( GLenum target, GLuint name ) );
WEB( void, glGenBuffersARB, ( GLsizei count, GLuint *pNames ) );
WEB( void, glDeleteBuffersARB, ( GLsizei count, const GLuint *pNames ) );
WEB( void, glBufferDataARB, ( GLenum target, GLsizeiptrARB size, const GLvoid *pData, GLenum usage ) );
WEB( void, glBufferSubData, ( GLenum target, GLintptr offset, GLsizeiptr size, const GLvoid *pData ) );
WEB( GLvoid *, glMapBufferARB, ( GLenum target, GLenum access ) );
WEB( void *, glMapBufferRange, ( GLenum target, GLintptr offset, GLsizeiptr size, GLbitfield access ) );
WEB( void, glFlushMappedBufferRange, ( GLenum target, GLintptr offset, GLsizeiptr size ) );
WEB( GLboolean, glUnmapBuffer, ( GLenum target ) );

WEB( void, glDeleteQueriesARB, ( GLsizei count, const GLuint *pNames ) );
WEB( void, glBeginQueryARB, ( GLenum target, GLuint query ) );
WEB( void, glEndQueryARB, ( GLenum target ) );
WEB( void, glGetQueryObjectuivARB, ( GLuint query, GLenum name, GLuint *pValue ) );
WEB( void, glGetQueryObjectivARB, ( GLuint query, GLenum name, GLint *pValue ) );

WEB( void, glEnable, ( GLenum what ) );
WEB( void, glDisable, ( GLenum what ) );
WEB( GLboolean, glIsEnabled, ( GLenum what ) );
WEB( void, glAlphaFunc, ( GLenum func, GLclampf ref ) );
WEB( void, glClipPlane, ( GLenum plane, const GLdouble *pEquation ) );
WEB( void, glColorMask, ( GLboolean r, GLboolean g, GLboolean b, GLboolean a ) );
WEB( void, glColorMaskIndexedEXT, ( GLuint index, GLboolean r, GLboolean g, GLboolean b, GLboolean a ) );
WEB( void, glClearColor, ( GLclampf r, GLclampf g, GLclampf b, GLclampf a ) );
WEB( void, glViewport, ( GLint x, GLint y, GLsizei width, GLsizei height ) );
WEB( void, glClearDepth, ( GLclampd depth ) );
WEB( void, glDepthRange, ( GLclampd zNear, GLclampd zFar ) );
WEB( void, glClear, ( GLbitfield mask ) );
WEB( void, glEnableVertexAttribArray, ( GLuint index ) );
WEB( void, glDisableVertexAttribArray, ( GLuint index ) );
WEB( void, glVertexAttribPointer, ( GLuint index, GLint size, GLenum type, GLboolean normalized, GLsizei stride, const GLvoid *pOffset ) );
WEB( void, glDrawRangeElementsBaseVertex, ( GLenum mode, GLuint start, GLuint end, GLsizei count, GLenum type, const GLvoid *pIndices, GLenum baseVertex ) );
WEB( void, glDrawRangeElements, ( GLenum mode, GLuint start, GLuint end, GLsizei count, GLenum type, const GLvoid *pIndices ) );
