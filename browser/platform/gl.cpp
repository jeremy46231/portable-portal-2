// the opengl that togl asks for, on webgl 2. it hands togl a function for every name, and shows finished frames on the page

#include <stdint.h>
#include <stdio.h>
#include <string.h>
#include <type_traits>
#include <SDL.h>
#include <emscripten.h>
#include <emscripten/html5.h>
#include "gl.h"
#include "net.h"
#include "stats.h"

static const GLubyte *Web_glGetString( GLenum name )
{
	switch ( name )
	{
	case GL_VERSION:
		return (const GLubyte *)"3.3 WebGL";
	case GL_EXTENSIONS:
		return (const GLubyte *)"GL_EXT_texture_compression_s3tc GL_EXT_texture_sRGB_decode GL_EXT_draw_buffers2 "
			"GL_ARB_vertex_buffer_object GL_ARB_occlusion_query GL_ARB_map_buffer_range GL_ARB_sync GL_ARB_framebuffer_object "
			"GL_ARB_vertex_array_bgra";
	}
	return (const GLubyte *)"WebGL";
}

// togl has no multisampling without samples
static void Web_glGetIntegerv( GLenum name, GLint *pValue )
{
	*pValue = name == GL_CONTEXT_PROFILE_MASK ? GL_CONTEXT_COMPATIBILITY_PROFILE_BIT : name == GL_MAX_TEXTURE_MAX_ANISOTROPY_EXT ? 16 : 0;
}

// asking waits for the graphics process, and togl asks after every frame
static GLenum Web_glGetError( void ) { return GL_NO_ERROR; }

// webgl never reports a fence as passed until the game's thread pauses, and the frame's own pause already waits
static GLsync Web_glFenceSync( GLenum, GLbitfield ) { return (GLsync)1; }
static GLenum Web_glClientWaitSync( GLsync, GLbitfield, GLuint64 ) { return GL_ALREADY_SIGNALED; }
static void Web_glDeleteSync( GLsync ) {}

static void Web_glGenSamplers( GLuint count, GLuint *pNames ) { glGenSamplers( count, pNames ); }

static void *GetCurrentDisplay() { return NULL; }
static const char *QueryExtensionsString( void *, int ) { return ""; }

// every function that togl can look up, with its exact type, because webassembly checks the type at each call
#define HAVE_GL_ARB_SYNC 1
#define GLchar GLcharARB
#define GL_EXT( x, major, minor )
#define GL_FUNC( ext, required, ret, fn, arg, call ) \
	typedef ret Type_##fn arg; \
	static ret Missing_##fn arg { WARN_ONCE( #fn " does nothing" ); return (ret)0; }
#define GL_FUNC_VOID( ext, required, fn, arg, call ) \
	typedef void Type_##fn arg; \
	static void Missing_##fn arg { WARN_ONCE( #fn " does nothing" ); }
#include "togl/linuxwin/glfuncs.h"
#undef GL_FUNC
#undef GL_FUNC_VOID

struct Entry_t
{
	const char *m_pName;
	void *m_pFunction;
};

template< typename Wanted_t, typename Given_t >
static void *Checked( Given_t *pFunction )
{
	static_assert( std::is_same_v< Wanted_t, Given_t > );
	return (void *)pFunction;
}

#define SAME( fn ) { #fn, Checked< Type_##fn >( fn ) }
#define AS( fn, other ) { #fn, Checked< Type_##fn >( other ) }
#define OURS( fn ) AS( fn, Web_##fn )
#define GL_FUNC( ext, required, ret, fn, arg, call ) { #fn, (void *)Missing_##fn },
#define GL_FUNC_VOID( ext, required, fn, arg, call ) { #fn, (void *)Missing_##fn },

static const Entry_t s_Entries[] = {
	{ "glXGetCurrentDisplay", (void *)GetCurrentDisplay },
	{ "glXQueryExtensionsString", (void *)QueryExtensionsString },
	OURS( glGetString ), OURS( glGetIntegerv ), OURS( glGetError ), OURS( glFenceSync ), OURS( glClientWaitSync ), OURS( glDeleteSync ),
	AS( glGenQueriesARB, glGenQueries ), OURS( glDeleteQueriesARB ), OURS( glBeginQueryARB ), OURS( glEndQueryARB ),
	OURS( glGetQueryObjectuivARB ), OURS( glGetQueryObjectivARB ),

	OURS( glActiveTexture ), OURS( glBindTexture ), OURS( glGenTextures ), OURS( glDeleteTextures ), OURS( glIsTexture ), OURS( glPixelStorei ),
	OURS( glTexParameteri ), OURS( glTexParameterfv ), OURS( glTexImage2D ), OURS( glTexSubImage2D ), OURS( glTexImage3D ),
	OURS( glCompressedTexImage2D ), OURS( glGetTexImage ),

	OURS( glBindFramebuffer ), OURS( glGenFramebuffers ), OURS( glDeleteFramebuffers ), OURS( glCheckFramebufferStatus ),
	OURS( glFramebufferTexture2D ), OURS( glFramebufferTexture3D ), OURS( glFramebufferRenderbuffer ), OURS( glDrawBuffer ), OURS( glDrawBuffers ),
	OURS( glReadBuffer ), OURS( glBlitFramebuffer ),

	OURS( glCreateShaderObjectARB ), OURS( glShaderSourceARB ), OURS( glCompileShaderARB ), OURS( glDeleteShader ), OURS( glCreateProgramObjectARB ),
	OURS( glDeleteObjectARB ), OURS( glAttachObjectARB ), OURS( glDetachObjectARB ), OURS( glBindAttribLocationARB ), OURS( glLinkProgramARB ),
	OURS( glGetObjectParameterivARB ), OURS( glGetInfoLogARB ), OURS( glGetUniformLocationARB ), OURS( glUseProgram ),
	OURS( glUniform4fv ), OURS( glUniform1i ), OURS( glUniform1iARB ), OURS( glUniform1f ),

	OURS( glBindBufferARB ), OURS( glGenBuffersARB ), OURS( glDeleteBuffersARB ), OURS( glBufferDataARB ), OURS( glBufferSubData ),
	OURS( glMapBufferARB ), OURS( glMapBufferRange ), OURS( glFlushMappedBufferRange ), OURS( glUnmapBuffer ),
	OURS( glEnableVertexAttribArray ), OURS( glDisableVertexAttribArray ), OURS( glVertexAttribPointer ),
	OURS( glDrawRangeElementsBaseVertex ), OURS( glDrawRangeElements ),

	OURS( glEnable ), OURS( glDisable ), OURS( glIsEnabled ), OURS( glAlphaFunc ), OURS( glClipPlane ), OURS( glColorMask ), OURS( glColorMaskIndexedEXT ),
	OURS( glClearColor ), OURS( glClearDepth ), OURS( glDepthRange ), OURS( glClear ), OURS( glViewport ),
	SAME( glBlendColor ), SAME( glBlendEquation ), SAME( glBlendFunc ), SAME( glClearStencil ), SAME( glDepthFunc ), SAME( glDepthMask ), SAME( glFrontFace ),
	SAME( glPolygonOffset ), SAME( glScissor ), SAME( glStencilFunc ), SAME( glStencilMask ), SAME( glStencilOp ), SAME( glStencilOpSeparate ),
	SAME( glStencilFuncSeparate ), SAME( glFlush ), SAME( glFinish ),
	OURS( glGenSamplers ), SAME( glDeleteSamplers ),
#include "togl/linuxwin/glfuncs.h"
};

extern "C" void *__wrap_SDL_GL_GetProcAddress( const char *pName )
{
	for ( const Entry_t &entry : s_Entries )
	{
		if ( !strcmp( entry.m_pName, pName ) )
			return entry.m_pFunction;
	}
	return NULL;
}

// ---------------------------------------------------------------- the page

bool g_bClipDistances, g_bParallelCompile, g_bShortTextures, g_bReadBack;
static bool s_bVsync = true;
static EMSCRIPTEN_WEBGL_CONTEXT_HANDLE s_hContext;

extern "C" SDL_GLContext __wrap_SDL_GL_CreateContext( SDL_Window * )
{
	if ( s_hContext )
		return (SDL_GLContext)s_hContext;
	EmscriptenWebGLContextAttributes attributes;
	emscripten_webgl_init_context_attributes( &attributes );
	attributes.majorVersion = 2;
	attributes.alpha = attributes.depth = attributes.antialias = false;
	attributes.powerPreference = EM_WEBGL_POWER_PREFERENCE_HIGH_PERFORMANCE;
	s_hContext = emscripten_webgl_create_context( "#canvas", &attributes );
	emscripten_webgl_make_context_current( s_hContext );
	for ( const char *pName : { "WEBGL_clip_cull_distance", "WEBGL_compressed_texture_s3tc", "WEBGL_compressed_texture_s3tc_srgb",
		"EXT_color_buffer_float", "EXT_float_blend", "EXT_texture_norm16", "EXT_texture_filter_anisotropic", "OES_texture_float_linear", "KHR_parallel_shader_compile" } )
	{
		if ( !emscripten_webgl_enable_extension( s_hContext, pName ) )
			fprintf( stderr, "webgl: this browser lacks %s\n", pName );
	}
	g_bClipDistances = emscripten_webgl_enable_extension( s_hContext, "WEBGL_clip_cull_distance" );
	g_bParallelCompile = emscripten_webgl_enable_extension( s_hContext, "KHR_parallel_shader_compile" );
	g_bShortTextures = emscripten_webgl_enable_extension( s_hContext, "EXT_texture_norm16" );
	g_bReadBack = EM_ASM_INT( { return navigator.userAgent.includes( "Firefox" ); } );
	EM_ASM( {
		const names = GLctx.getExtension( 'WEBGL_debug_renderer_info' );
		out( 'webgl: drawing with ' + GLctx.getParameter( names ? names.UNMASKED_RENDERER_WEBGL : GLctx.RENDERER ) );
	} );
	return (SDL_GLContext)s_hContext;
}

extern "C" int __wrap_SDL_GL_MakeCurrent( SDL_Window *, SDL_GLContext ) { return 0; }
extern "C" void __wrap_SDL_GL_DeleteContext( SDL_GLContext ) {}
extern "C" int __wrap_SDL_GL_SetSwapInterval( int interval ) { s_bVsync = interval; return 0; }

// sdl asks for the size of the screen. the page counts in larger units than pixels on a sharp screen
extern "C" void __wrap_emscripten_get_screen_size( int *pWidth, int *pHeight )
{
	*pWidth = MAIN_THREAD_EM_ASM_INT( { return Math.round( Math.max( screen.width, innerWidth ) * devicePixelRatio ); } );
	*pHeight = MAIN_THREAD_EM_ASM_INT( { return Math.round( Math.max( screen.height, innerHeight ) * devicePixelRatio ); } );
}

// a finished frame reaches the page only while the game's thread is paused, and so do keys and the mouse
EM_ASYNC_JS( void, WaitForPage, ( bool vsync, int limit ), {
	await new Promise( ( done ) => {
		if ( vsync )
		{
			// a page that is being hidden gets no more frames
			const timer = limit && setTimeout( done, limit );
			return requestAnimationFrame( () => {
				clearTimeout( timer );
				done();
			} );
		}
		// a timer would wait at least 4 milliseconds
		const channel = Module.pause = Module.pause || new MessageChannel();
		channel.port1.onmessage = done;
		channel.port2.postMessage( 0 );
	} );
} );

extern "C" void __wrap_SDL_GL_SwapWindow( SDL_Window *pWindow )
{
	static int s_nWidth, s_nHeight;
	int width, height;
	SDL_GetWindowSize( pWindow, &width, &height );
	if ( width != s_nWidth || height != s_nHeight )
		MAIN_THREAD_ASYNC_EM_ASM( { Module.onResolution( $0, $1 ); }, width, height );
	s_nWidth = width;
	s_nHeight = height;
	double start = emscripten_get_now();
	WaitForPage( s_bVsync && !Net_IsPageHidden(), Net_InRoom() ? 200 : 0 );
	g_GLStats.m_flWait += emscripten_get_now() - start;
	static bool s_bDrawn;
	if ( !s_bDrawn && g_GLStats.m_nDraws )
	{
		s_bDrawn = true;
		MAIN_THREAD_ASYNC_EM_ASM( { Module.onFirstPicture(); } );
	}
	{
		CWait wait( WAIT_QUERIES );
		Queries_FrameEnd();
	}
	// loading has few frames, but long ones
	static double s_flLast;
	Programs_FrameEnd( std::max( 2.0, ( start - s_flLast ) / 10 ) );
	s_flLast = emscripten_get_now();
	Stats_FrameEnd();
}
