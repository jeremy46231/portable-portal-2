// occlusion queries. webgl says only whether anything was visible, which is enough for glows. automatic exposure needs to
// know how many pixels passed its alpha test. that draw is repeated in a small picture, whose average is the share that
// passed, and one more query for each bit of that number brings it back. reading pixels back would be simpler, but chrome
// 159 stops the game for it until the graphics process has caught up. firefox is the other way round: each question about a
// query waits for its graphics process, so there the number goes through a buffer, which is read once a fence has passed

#include <stdint.h>
#include <map>
#include "gl.h"

static const GLuint VISIBLE = 1 << 16;
static const int WIDTH = 512, HEIGHT = 256, LEVELS = 10;

struct Count_t
{
	GLuint m_bits[SHARE_BITS];
	int m_nPixels;
	GLuint m_nResult;
	bool m_bDrawn;			// the picture waits for the end of the game's query
	bool m_bWaiting;		// the bits are on their way, and m_nResult is old
	GLuint m_buffer;		// with g_bReadBack, these two take the place of m_bits
	GLsync m_fence;
};

static std::map< GLuint, Count_t > s_Counts;
static GLuint s_nActive;
static GLuint s_Picture;
static int s_nPolls;

static void Forget( GLuint query )
{
	auto found = s_Counts.find( query );
	if ( found == s_Counts.end() )
		return;
	glDeleteQueries( SHARE_BITS, found->second.m_bits );
	glDeleteBuffers( 1, &found->second.m_buffer );
	glDeleteSync( found->second.m_fence );
	s_Counts.erase( found );
}

void Web_glDeleteQueriesARB( GLsizei count, const GLuint *pNames )
{
	for ( int i = 0; i < count; i++ )
		Forget( pNames[i] );
	glDeleteQueries( count, pNames );
}

void Web_glBeginQueryARB( GLenum, GLuint query )
{
	s_nActive = query;
	glBeginQuery( GL_ANY_SAMPLES_PASSED, query );
}

void CountPixels( GLenum mode, GLsizei count, GLenum type, const GLvoid *pIndices )
{
	Texture_t *pColor = ColorTarget( DrawFramebuffer() );
	if ( !s_nActive || !pColor )
		return;
	Count_t &wanted = s_Counts[s_nActive];
	if ( wanted.m_bWaiting )
		return;
	static GLuint s_Framebuffer;
	if ( !s_Framebuffer )
	{
		glGenTextures( 1, &s_Picture );
		BindReal( 0, TARGET_2D, s_Picture );
		glTexStorage2D( GL_TEXTURE_2D, LEVELS, GL_RGBA16F, WIDTH, HEIGHT );
		glGenFramebuffers( 1, &s_Framebuffer );
		glBindFramebuffer( GL_FRAMEBUFFER, s_Framebuffer );
		glFramebufferTexture2D( GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_TEXTURE_2D, s_Picture, 0 );
		BindForDraw( 0, TARGET_2D );
	}
	glBindFramebuffer( GL_FRAMEBUFFER, s_Framebuffer );
	SuspendState();
	glViewport( 0, 0, WIDTH, HEIGHT );
	const float zero[4] = {};
	glClearBufferfv( GL_COLOR, 0, zero );
	glDrawElements( mode, count, type, pIndices );
	RestoreState();
	ForgetRealFramebuffers();
	wanted.m_nPixels = pColor->m_nWidth * pColor->m_nHeight;
	wanted.m_bDrawn = true;
}

void Web_glEndQueryARB( GLenum )
{
	glEndQuery( GL_ANY_SAMPLES_PASSED );
	auto found = s_Counts.find( s_nActive );
	s_nActive = 0;
	if ( found == s_Counts.end() || !found->second.m_bDrawn )
		return;
	Count_t &wanted = found->second;
	MakeMipmaps( s_Picture );
	if ( g_bReadBack )
	{
		if ( !wanted.m_buffer )
		{
			glGenBuffers( 1, &wanted.m_buffer );
			glBindBuffer( GL_PIXEL_PACK_BUFFER, wanted.m_buffer );
			glBufferData( GL_PIXEL_PACK_BUFFER, 4, NULL, GL_STREAM_READ );
		}
		DrawShare( s_Picture, LEVELS - 1, wanted.m_buffer );
		wanted.m_fence = glFenceSync( GL_SYNC_GPU_COMMANDS_COMPLETE, 0 );
	}
	else
	{
		if ( !wanted.m_bits[0] )
			glGenQueries( SHARE_BITS, wanted.m_bits );
		DrawShare( s_Picture, LEVELS - 1, 0, wanted.m_bits );
	}
	wanted.m_bDrawn = false;
	wanted.m_bWaiting = true;
}

static void Collect( Count_t &wanted )
{
	if ( !wanted.m_bWaiting )
		return;
	GLuint share = 0;
	if ( g_bReadBack )
	{
		GLint status = GL_UNSIGNALED;
		glGetSynciv( wanted.m_fence, GL_SYNC_STATUS, 1, NULL, &status );
		if ( status != GL_SIGNALED )
			return;
		uint8_t pixel[4] = {};
		glBindBuffer( GL_PIXEL_PACK_BUFFER, wanted.m_buffer );
		glGetBufferSubData( GL_PIXEL_PACK_BUFFER, 0, sizeof( pixel ), pixel );
		glBindBuffer( GL_PIXEL_PACK_BUFFER, 0 );
		glDeleteSync( wanted.m_fence );
		wanted.m_fence = NULL;
		share = pixel[0] | pixel[1] << 8;
	}
	else
	{
		for ( int i = SHARE_BITS; i--; )
		{
			GLuint value = 0;
			glGetQueryObjectuiv( wanted.m_bits[i], GL_QUERY_RESULT_AVAILABLE, &value );
			if ( !value )
				return;
			glGetQueryObjectuiv( wanted.m_bits[i], GL_QUERY_RESULT, &value );
			share |= ( value != 0 ) << i;
		}
	}
	wanted.m_bWaiting = false;
	wanted.m_nResult = (uint64_t)share * wanted.m_nPixels >> ( SHARE_BITS - 1 );
}

void Queries_FrameEnd()
{
	s_nPolls = 0;
	for ( auto &count : s_Counts )
		Collect( count.second );
}

void Web_glGetQueryObjectuivARB( GLuint query, GLenum name, GLuint *pValue )
{
	auto found = s_Counts.find( query );
	if ( found != s_Counts.end() )
	{
		*pValue = name == GL_QUERY_RESULT ? found->second.m_nResult : !found->second.m_bWaiting;
	}
	else
	{
		glGetQueryObjectuiv( query, name, pValue );
		if ( name == GL_QUERY_RESULT )
			*pValue *= VISIBLE;
	}
	// a result arrives between frames, so a caller that waits inside a frame would never stop
	if ( name != GL_QUERY_RESULT && !*pValue && ++s_nPolls > 10000 )
		*pValue = 1;
}

void Web_glGetQueryObjectivARB( GLuint query, GLenum name, GLint *pValue )
{
	Web_glGetQueryObjectuivARB( query, name, (GLuint *)pValue );
}
