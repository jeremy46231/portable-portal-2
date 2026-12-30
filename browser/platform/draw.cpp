// programs, buffers and draws. togl compiles and links in the order that d3d asks for, but the text of a webgl program also
// depends on the alpha test, so programs are made at their first draw

#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <algorithm>
#include <map>
#include <emscripten/html5.h>
#include "gl.h"
#include "stats.h"

GLStats_t g_GLStats;
State_t g_State = { .m_alphaFunc = GL_ALWAYS, .m_bColorMask = { true, true, true, true } };

// ---------------------------------------------------------------- shaders and programs

enum Uniform_t { U_VC, U_BONES, U_PC, U_SCREEN, U_BOOLS, U_FBOOLS, U_INT0, U_BLUEFIRST, U_CLIP, U_ALPHAREF, U_OUTPUTMODE, U_SAMPLERMODES, U_COUNT };
// uniform locations that togl gets: the kind in the high bits, the index in the low ones
#define LOCATION( kind, index ) ( ( kind ) << 12 | ( index ) )

struct RealProgram_t
{
	GLuint m_name, m_vertex, m_fragment;
	bool m_bReady;					// the settings below are filled in
	GLint m_locations[U_COUNT];
	GLint m_bools[16], m_fbools[16];
	// what the program holds now
	float m_vc[256][4], m_bones[256][4], m_pc[256][4];
	float m_screen[4], m_clip[2][4], m_flAlphaRef;
	int m_nInt0, m_nBlueFirst, m_nOutputMode, m_samplerModes[2];
	uint32_t m_nBoolValues, m_nFBoolValues;
};

struct Program_t
{
	GLuint m_name;
	Shader_t *m_pVertex, *m_pFragment;
	float m_screen[4];
	std::map< GLenum, RealProgram_t * > m_real;		// by alpha function
};

static std::vector< Shader_t * > s_Shaders = { NULL };
static std::vector< Program_t * > s_Programs = { NULL };
// togl tells shaders and programs apart only by which function it calls, and asks one function about both
static const GLuint FIRST_PROGRAM = 1 << 24;

// programs that no draw has used yet, by the names that togl knows
static std::vector< std::pair< GLuint, GLenum > > s_Started;
static double s_flFrameStart;

static Program_t *s_pProgram;
static RealProgram_t *s_pReal;
static bool s_bRealBound;

// the values togl last set
static float s_VC[256][4], s_Bones[256][4], s_PC[256][4];
static int s_nInt0;
static uint32_t s_nBools, s_nFBools;

static Program_t *FindProgram( GLuint name ) { return name ? s_Programs[name - FIRST_PROGRAM] : NULL; }

GLhandleARB Web_glCreateShaderObjectARB( GLenum type )
{
	Shader_t *pShader = new Shader_t();
	pShader->m_type = type;
	s_Shaders.push_back( pShader );
	g_GLStats.m_nShaders++;
	return s_Shaders.size() - 1;
}

void Web_glShaderSourceARB( GLhandleARB shader, GLsizei, const GLcharARB **ppText, const GLint *pLengths )
{
	s_Shaders[shader]->m_source.assign( *ppText, pLengths ? *pLengths : strlen( *ppText ) );
	s_Shaders[shader]->m_body.clear();
}

void Web_glCompileShaderARB( GLhandleARB ) {}

void Web_glDeleteShader( GLuint shader )
{
	delete s_Shaders[shader];
	s_Shaders[shader] = NULL;
}

GLhandleARB Web_glCreateProgramObjectARB()
{
	s_Programs.push_back( new Program_t{ .m_name = FIRST_PROGRAM + (GLuint)s_Programs.size() } );
	return s_Programs.back()->m_name;
}

static void DropReal( Program_t &program )
{
	for ( auto &entry : program.m_real )
	{
		if ( entry.second == s_pReal )
			s_pReal = NULL;
		if ( !entry.second->m_bReady )
		{
			glDeleteShader( entry.second->m_vertex );
			glDeleteShader( entry.second->m_fragment );
		}
		glDeleteProgram( entry.second->m_name );
		delete entry.second;
	}
	program.m_real.clear();
}

void Web_glDeleteObjectARB( GLhandleARB name )
{
	Program_t *pProgram = FindProgram( name );
	if ( pProgram == s_pProgram )
		s_pProgram = NULL;
	DropReal( *pProgram );
	delete pProgram;
	s_Programs[name - FIRST_PROGRAM] = NULL;
}

void Web_glAttachObjectARB( GLhandleARB program, GLhandleARB shader )
{
	Shader_t *pShader = s_Shaders[shader];
	( pShader->m_type == GL_VERTEX_SHADER ? FindProgram( program )->m_pVertex : FindProgram( program )->m_pFragment ) = pShader;
}

void Web_glDetachObjectARB( GLhandleARB program, GLhandleARB ) { DropReal( *FindProgram( program ) ); }

// the translator's v0 to v15 always get locations 0 to 15
void Web_glBindAttribLocationARB( GLhandleARB, GLuint, const GLcharARB * ) {}

static GLuint Compile( GLenum type, const std::string &text )
{
	GLuint shader = glCreateShader( type );
	const char *pText = text.c_str();
	glShaderSource( shader, 1, &pText, NULL );
	glCompileShader( shader );
	return shader;
}

// the browser compiles on other threads until something asks about the program
static RealProgram_t *StartReal( const Program_t &program, GLenum alphaFunc )
{
	g_GLStats.m_nCompiled++;
	RealProgram_t *pReal = new RealProgram_t();
	pReal->m_vertex = Compile( GL_VERTEX_SHADER, VertexText( *program.m_pVertex, *program.m_pFragment ) );
	pReal->m_fragment = Compile( GL_FRAGMENT_SHADER, FragmentText( *program.m_pFragment, alphaFunc ) );
	pReal->m_name = glCreateProgram();
	glAttachShader( pReal->m_name, pReal->m_vertex );
	glAttachShader( pReal->m_name, pReal->m_fragment );
	glLinkProgram( pReal->m_name );
	return pReal;
}

void Web_glLinkProgramARB( GLhandleARB name )
{
	CWait wait( WAIT_SHADERS );
	Program_t &program = *FindProgram( name );
	DropReal( program );
	for ( Shader_t *pShader : { program.m_pVertex, program.m_pFragment } )
	{
		if ( pShader->m_body.empty() )
			ParseShader( *pShader );
	}
	// the game asks for a list of programs while it starts, long before it draws with them
	program.m_real[GL_ALWAYS] = StartReal( program, GL_ALWAYS );
	s_Started.push_back( { name, GL_ALWAYS } );
}

int ProgramsUnderway() { return s_Started.size(); }

void Web_glGetObjectParameterivARB( GLhandleARB, GLenum name, GLint *pValue ) { *pValue = name != GL_OBJECT_INFO_LOG_LENGTH; }

void Web_glGetInfoLogARB( GLhandleARB, GLsizei, GLsizei *pLength, GLcharARB *pLog )
{
	*pLength = 0;
	*pLog = 0;
}

GLint Web_glGetUniformLocationARB( GLhandleARB name, const GLcharARB *pName )
{
	Program_t &program = *FindProgram( name );
	const char *pIndex = strpbrk( pName, "[0123456789" );
	int index = pIndex ? atoi( pIndex + ( *pIndex == '[' ) ) : 0;
	std::string base( pName, pIndex ? pIndex - pName : strlen( pName ) );
	if ( base == "vc" )
		return index < program.m_pVertex->m_nFloats ? LOCATION( U_VC, index ) : -1;
	if ( base == "vcbones" )
		return program.m_pVertex->m_nBones ? LOCATION( U_BONES, 0 ) : -1;
	if ( base == "pc" )
		return index < program.m_pFragment->m_nFloats ? LOCATION( U_PC, index ) : -1;
	if ( base == "vcscreen" )
		return LOCATION( U_SCREEN, 0 );
	if ( base == "b" )
		return program.m_pVertex->m_bools & 1u << index ? LOCATION( U_BOOLS, index ) : -1;
	if ( base == "fb" )
		return program.m_pFragment->m_bools & 1u << index ? LOCATION( U_FBOOLS, index ) : -1;
	if ( !strcmp( pName, "i0" ) )
		return program.m_pVertex->m_bInt0 ? LOCATION( U_INT0, 0 ) : -1;
	return -1;
}

void Web_glUseProgram( GLuint name ) { s_pProgram = FindProgram( name ); }

void Web_glUniform4fv( GLint location, GLsizei count, const GLfloat *pValues )
{
	float ( *pTo )[4] = NULL;
	switch ( location >> 12 )
	{
	case U_VC: pTo = s_VC; break;
	case U_BONES: pTo = s_Bones; break;
	case U_PC: pTo = s_PC; break;
	case U_SCREEN:
		memcpy( s_pProgram->m_screen, pValues, sizeof( s_pProgram->m_screen ) );
		return;
	default:
		return;
	}
	int first = location & 0xFFF;
	memcpy( pTo[first], pValues, std::min( count, 256 - first ) * sizeof( float[4] ) );
}

void Web_glUniform1i( GLint location, GLint value )
{
	uint32_t bit = 1u << ( location & 31 );
	switch ( location >> 12 )
	{
	case U_BOOLS: s_nBools = value ? s_nBools | bit : s_nBools & ~bit; break;
	case U_FBOOLS: s_nFBools = value ? s_nFBools | bit : s_nFBools & ~bit; break;
	case U_INT0: s_nInt0 = value; break;
	}
}
void Web_glUniform1iARB( GLint, GLint ) {}
void Web_glUniform1f( GLint, GLfloat ) {}

static void PrintFailure( const Program_t &program, const RealProgram_t &real, GLenum alphaFunc )
{
	static int s_nPrinted;
	if ( ++s_nPrinted > 6 )
		return;
	char log[2000];
	glGetProgramInfoLog( real.m_name, sizeof( log ), NULL, log );
	fprintf( stderr, "webgl: a program did not link: %s\n", log );
	for ( GLuint shader : { real.m_vertex, real.m_fragment } )
	{
		glGetShaderInfoLog( shader, sizeof( log ), NULL, log );
		if ( *log )
			fprintf( stderr, "%s\n%s\n", log, ( shader == real.m_vertex ? VertexText( *program.m_pVertex, *program.m_pFragment )
				: FragmentText( *program.m_pFragment, alphaFunc ) ).c_str() );
	}
}

static void FinishReal( const Program_t &program, RealProgram_t &real, GLenum alphaFunc )
{
	GLuint name = real.m_name;
	GLint linked = 0;
	glGetProgramiv( name, GL_LINK_STATUS, &linked );
	if ( !linked )
		PrintFailure( program, real, alphaFunc );
	glDeleteShader( real.m_vertex );
	glDeleteShader( real.m_fragment );

	static const char *s_pNames[U_COUNT] = { "vc", "vcbones", "pc", "vcscreen", "", "", "i0", "blueFirst", "clipPlane", "alphaRef", "outputMode", "samplerModes" };
	for ( int i = 0; i < U_COUNT; i++ )
		real.m_locations[i] = *s_pNames[i] ? glGetUniformLocation( name, s_pNames[i] ) : -1;
	glUseProgram( name );
	s_bRealBound = false;
	char text[32];
	for ( int i = 0; i < 16; i++ )
	{
		snprintf( text, sizeof( text ), "b%d", i );
		real.m_bools[i] = program.m_pVertex->m_bools & 1u << i ? glGetUniformLocation( name, text ) : -1;
		snprintf( text, sizeof( text ), "fb%d", i );
		real.m_fbools[i] = program.m_pFragment->m_bools & 1u << i ? glGetUniformLocation( name, text ) : -1;
		snprintf( text, sizeof( text ), "sampler%d", i );
		GLint sampler = glGetUniformLocation( name, text );
		if ( sampler >= 0 )
			glUniform1i( sampler, i );
	}
	real.m_bReady = true;
}

// a browser that does not say when a program is done waits for it at any question
static bool IsDone( GLuint name, bool bUnknown )
{
	GLint done = bUnknown;
	if ( g_bParallelCompile )
		glGetProgramiv( name, GL_COMPLETION_STATUS_KHR, &done );
	return done;
}

// asking about a program that is still compiling waits for it, and even a finished one costs milliseconds. so that happens
// between frames, before the first draw
void Programs_FrameEnd( double budget )
{
	double start = emscripten_get_now();
	auto bDone = [=]( const std::pair< GLuint, GLenum > &started ) {
		Program_t *pProgram = FindProgram( started.first );
		auto found = pProgram ? pProgram->m_real.find( started.second ) : decltype( pProgram->m_real.end() )();
		if ( !pProgram || found == pProgram->m_real.end() || found->second->m_bReady )
			return true;
		if ( emscripten_get_now() - start > budget )
			return false;
		if ( !IsDone( found->second->m_name, true ) )
			return false;
		GLint done = 0;
		// togl has programs of its own that no draw here uses, in text that webgl does not take
		glGetProgramiv( found->second->m_name, GL_LINK_STATUS, &done );
		if ( done )
			FinishReal( *pProgram, *found->second, started.second );
		return true;
	};
	s_Started.erase( std::remove_if( s_Started.begin(), s_Started.end(), bDone ), s_Started.end() );
	s_flFrameStart = emscripten_get_now();
}

// sends the values that differ from what the program holds, which starts as all zeros
static void SendFloats( GLint location, float ( *pHeld )[4], const float ( *pWanted )[4], int count )
{
	if ( location < 0 )
		return;
	int first = 0;
	while ( first < count && !memcmp( pHeld[first], pWanted[first], sizeof( float[4] ) ) )
		first++;
	while ( count > first && !memcmp( pHeld[count - 1], pWanted[count - 1], sizeof( float[4] ) ) )
		count--;
	if ( first == count )
		return;
	memcpy( pHeld[first], pWanted[first], ( count - first ) * sizeof( float[4] ) );
	// webgl can start in the middle of an array only through a location of its own, and emscripten numbers those in order
	glUniform4fv( location + first, count - first, pWanted[first] );
}

static void SendInt( GLint location, int &held, int wanted )
{
	if ( location >= 0 && held != wanted )
		glUniform1i( location, held = wanted );
}

static void SendBools( const GLint *pLocations, uint32_t &held, uint32_t wanted )
{
	for ( int i = 0; i < 16; i++ )
	{
		if ( ( held ^ wanted ) >> i & 1 && pLocations[i] >= 0 )
			glUniform1i( pLocations[i], wanted >> i & 1 );
	}
	held = wanted;
}

// ---------------------------------------------------------------- buffers

struct Buffer_t
{
	GLsizeiptr m_nSize;
	char *m_pMemory;				// indices that change all the time stay here, and each draw uploads its own
	char *m_pMapped;
	GLintptr m_nMapOffset;
	GLsizeiptr m_nMapSize;
	bool m_bExplicitFlush;
};

struct Attribute_t
{
	GLuint m_buffer;
	GLint m_nSize;
	GLenum m_type;
	GLboolean m_bNormalized;
	GLsizei m_nStride;
	intptr_t m_nOffset;

	bool operator==( const Attribute_t &other ) const { return !memcmp( this, &other, sizeof( *this ) ); }
};

static Attribute_t s_Attributes[16], s_RealAttributes[16];
static std::vector< Buffer_t > s_Buffers( 1 );
static GLuint s_BoundBuffer[2], s_RealBoundBuffer[2];		// vertices, indices

static int BufferIndex( GLenum target ) { return target == GL_ELEMENT_ARRAY_BUFFER; }

static void BindRealBuffer( GLenum target, GLuint name )
{
	GLuint &real = s_RealBoundBuffer[BufferIndex( target )];
	if ( real != name )
		glBindBuffer( target, real = name );
}

static Buffer_t &UseBuffer( GLenum target )
{
	GLuint name = s_BoundBuffer[BufferIndex( target )];
	BindRealBuffer( target, name );
	return s_Buffers[name];
}

void Web_glBindBufferARB( GLenum target, GLuint name ) { s_BoundBuffer[BufferIndex( target )] = name; }

void Web_glGenBuffersARB( GLsizei count, GLuint *pNames )
{
	glGenBuffers( count, pNames );
	for ( int i = 0; i < count; i++ )
	{
		if ( pNames[i] >= s_Buffers.size() )
			s_Buffers.resize( pNames[i] + 256 );
	}
}

void Web_glDeleteBuffersARB( GLsizei count, const GLuint *pNames )
{
	glDeleteBuffers( count, pNames );
	for ( int i = 0; i < count; i++ )
	{
		g_GLStats.m_nBufferBytes -= s_Buffers[pNames[i]].m_nSize;
		free( s_Buffers[pNames[i]].m_pMemory );
		if ( !s_Buffers[pNames[i]].m_pMemory )
			free( s_Buffers[pNames[i]].m_pMapped );
		s_Buffers[pNames[i]] = Buffer_t();
		std::replace( s_BoundBuffer, s_BoundBuffer + 2, pNames[i], 0u );
		std::replace( s_RealBoundBuffer, s_RealBoundBuffer + 2, pNames[i], 0u );
		// webgl unbinds it from the attributes too, and the next buffer can get the same name
		for ( Attribute_t &real : s_RealAttributes )
		{
			if ( real.m_buffer == pNames[i] )
				memset( &real, 0, sizeof( real ) );
		}
	}
}

void Web_glBufferDataARB( GLenum target, GLsizeiptrARB size, const GLvoid *pData, GLenum usage )
{
	CWait wait( WAIT_BUFFERS );
	Buffer_t &buffer = UseBuffer( target );
	g_GLStats.m_nBufferBytes += size - buffer.m_nSize;
	buffer.m_nSize = size;
	// chrome on a mac waits for the graphics card when an index buffer changes after a draw used it
	if ( target == GL_ELEMENT_ARRAY_BUFFER && usage != GL_STATIC_DRAW )
	{
		buffer.m_pMemory = (char *)realloc( buffer.m_pMemory, size );
		if ( pData )
			memcpy( buffer.m_pMemory, pData, size );
		return;
	}
	glBufferData( target, size, pData, usage );
}

void Web_glBufferSubData( GLenum target, GLintptr offset, GLsizeiptr size, const GLvoid *pData )
{
	CWait wait( WAIT_BUFFERS );
	if ( char *pMemory = UseBuffer( target ).m_pMemory )
		memcpy( pMemory + offset, pData, size );
	else
		glBufferSubData( target, offset, size, pData );
}

void *Web_glMapBufferRange( GLenum target, GLintptr offset, GLsizeiptr size, GLbitfield access )
{
	Buffer_t &buffer = UseBuffer( target );
	buffer.m_pMapped = buffer.m_pMemory ? buffer.m_pMemory + offset : (char *)malloc( size );
	buffer.m_nMapOffset = offset;
	buffer.m_nMapSize = size;
	buffer.m_bExplicitFlush = access & GL_MAP_FLUSH_EXPLICIT_BIT;
	return buffer.m_pMapped;
}

GLvoid *Web_glMapBufferARB( GLenum target, GLenum )
{
	return Web_glMapBufferRange( target, 0, UseBuffer( target ).m_nSize, 0 );
}

void Web_glFlushMappedBufferRange( GLenum target, GLintptr offset, GLsizeiptr size )
{
	CWait wait( WAIT_BUFFERS );
	Buffer_t &buffer = UseBuffer( target );
	if ( !buffer.m_pMemory )
		glBufferSubData( target, buffer.m_nMapOffset + offset, size, buffer.m_pMapped + offset );
}

GLboolean Web_glUnmapBuffer( GLenum target )
{
	CWait wait( WAIT_BUFFERS );
	Buffer_t &buffer = UseBuffer( target );
	if ( !buffer.m_pMemory )
	{
		if ( !buffer.m_bExplicitFlush )
			glBufferSubData( target, buffer.m_nMapOffset, buffer.m_nMapSize, buffer.m_pMapped );
		free( buffer.m_pMapped );
	}
	buffer.m_pMapped = NULL;
	return GL_TRUE;
}

// returns where the draw finds its indices
static const void *ApplyIndices( GLsizei count, GLenum type, const void *pIndices )
{
	const Buffer_t &buffer = s_Buffers[s_BoundBuffer[1]];
	if ( !buffer.m_pMemory )
	{
		BindRealBuffer( GL_ELEMENT_ARRAY_BUFFER, s_BoundBuffer[1] );
		return pIndices;
	}
	static GLuint s_Ring[256];
	static uint8_t s_nNext;
	if ( !s_Ring[0] )
		glGenBuffers( std::size( s_Ring ), s_Ring );
	BindRealBuffer( GL_ELEMENT_ARRAY_BUFFER, s_Ring[s_nNext++] );
	glBufferData( GL_ELEMENT_ARRAY_BUFFER, count * ( type == GL_UNSIGNED_INT ? 4 : 2 ), buffer.m_pMemory + (intptr_t)pIndices, GL_STREAM_DRAW );
	return NULL;
}

// ---------------------------------------------------------------- vertex attributes

static uint32_t s_nEnabled, s_nRealEnabled, s_nBlueFirst;

void Web_glEnableVertexAttribArray( GLuint index ) { s_nEnabled |= 1 << index; }
void Web_glDisableVertexAttribArray( GLuint index ) { s_nEnabled &= ~( 1 << index ); }

void Web_glVertexAttribPointer( GLuint index, GLint size, GLenum type, GLboolean normalized, GLsizei stride, const GLvoid *pOffset )
{
	bool bBlueFirst = size == GL_BGRA;
	s_nBlueFirst = bBlueFirst ? s_nBlueFirst | 1 << index : s_nBlueFirst & ~( 1 << index );
	Attribute_t &attribute = s_Attributes[index];
	memset( &attribute, 0, sizeof( attribute ) );
	attribute.m_buffer = s_BoundBuffer[0];
	attribute.m_nSize = bBlueFirst ? 4 : size;
	attribute.m_type = type;
	attribute.m_bNormalized = normalized;
	attribute.m_nStride = stride;
	attribute.m_nOffset = (intptr_t)pOffset;
}

static void SetEnabled( uint32_t enabled )
{
	for ( uint32_t changed = enabled ^ s_nRealEnabled; changed; changed &= changed - 1 )
	{
		int index = __builtin_ctz( changed );
		enabled & 1 << index ? glEnableVertexAttribArray( index ) : glDisableVertexAttribArray( index );
	}
	s_nRealEnabled = enabled;
}

// webgl has no base vertex, so the attributes start that many vertices later
static void ApplyAttributes( int baseVertex )
{
	uint32_t enabled = 0;
	for ( uint32_t left = s_nEnabled; left; left &= left - 1 )
	{
		int index = __builtin_ctz( left );
		Attribute_t wanted = s_Attributes[index];
		if ( !wanted.m_buffer )
			continue;
		enabled |= 1 << index;
		wanted.m_nOffset += (intptr_t)baseVertex * wanted.m_nStride;
		if ( s_RealAttributes[index] == wanted )
			continue;
		BindRealBuffer( GL_ARRAY_BUFFER, wanted.m_buffer );
		glVertexAttribPointer( index, wanted.m_nSize, wanted.m_type, wanted.m_bNormalized, wanted.m_nStride, (const void *)wanted.m_nOffset );
		s_RealAttributes[index] = wanted;
	}
	SetEnabled( enabled );
}

// ---------------------------------------------------------------- fixed state

// switches that a copy turns off for a moment
static const GLenum s_Switches[] = { GL_BLEND, GL_SCISSOR_TEST, GL_STENCIL_TEST, GL_DEPTH_TEST, GL_CULL_FACE, GL_CLIP_PLANE0, GL_CLIP_PLANE1, GL_SAMPLE_ALPHA_TO_COVERAGE };
static const uint32_t DEPTH_TEST = 1 << 3;
static uint32_t s_nSwitches;
static GLint s_Viewport[4];

static void SetMask( uint32_t mask )
{
	static uint32_t s_nReal = 15;
	if ( mask != s_nReal )
		glColorMask( mask & 1, mask >> 1 & 1, mask >> 2 & 1, mask >> 3 & 1 );
	s_nReal = mask;
}

void SuspendState()
{
	for ( size_t i = 0; i < std::size( s_Switches ); i++ )
	{
		if ( s_nSwitches & 1 << i )
			glDisable( s_Switches[i] );
	}
	SetMask( 15 );
}

void RestoreState()
{
	for ( size_t i = 0; i < std::size( s_Switches ); i++ )
	{
		if ( s_nSwitches & 1 << i )
			glEnable( s_Switches[i] );
	}
	glViewport( s_Viewport[0], s_Viewport[1], s_Viewport[2], s_Viewport[3] );
}

static void ApplyColorMask( bool bOpaque )
{
	const bool *pMask = g_State.m_bColorMask;
	SetMask( pMask[0] | pMask[1] << 1 | pMask[2] << 2 | ( pMask[3] && !bOpaque ) << 3 );
}

// returns whether webgl itself lacks the switch
static bool SetState( GLenum what, bool bOn )
{
	if ( what == GL_CLIP_PLANE0 || what == GL_CLIP_PLANE1 )
	{
		g_State.m_bClip[what - GL_CLIP_PLANE0] = bOn;
		if ( !g_bClipDistances )
			return true;
	}
	for ( size_t i = 0; i < std::size( s_Switches ); i++ )
	{
		if ( s_Switches[i] == what )
		{
			s_nSwitches = bOn ? s_nSwitches | 1 << i : s_nSwitches & ~( 1 << i );
			return false;
		}
	}
	if ( what == GL_ALPHA_TEST )
		g_State.m_bAlphaTest = bOn;
	if ( what == GL_FRAMEBUFFER_SRGB )
		g_State.m_bSRGBWrite = bOn;
	return what != GL_POLYGON_OFFSET_FILL;
}

void Web_glEnable( GLenum what )
{
	if ( !SetState( what, true ) )
		glEnable( what );
}

void Web_glDisable( GLenum what )
{
	if ( !SetState( what, false ) )
		glDisable( what );
}

GLboolean Web_glIsEnabled( GLenum what ) { return glIsEnabled( what ); }

void Web_glAlphaFunc( GLenum func, GLclampf ref )
{
	g_State.m_alphaFunc = func;
	g_State.m_flAlphaRef = ref;
}

void Web_glClipPlane( GLenum plane, const GLdouble *pEquation )
{
	std::copy( pEquation, pEquation + 4, g_State.m_flClip[plane - GL_CLIP_PLANE0] );
}

void Web_glColorMask( GLboolean r, GLboolean g, GLboolean b, GLboolean a )
{
	const bool mask[4] = { !!r, !!g, !!b, !!a };
	std::copy( mask, mask + 4, g_State.m_bColorMask );
}

void Web_glColorMaskIndexedEXT( GLuint index, GLboolean r, GLboolean g, GLboolean b, GLboolean a )
{
	if ( index == 0 )
		Web_glColorMask( r, g, b, a );
}

void Web_glClearColor( GLclampf r, GLclampf g, GLclampf b, GLclampf a )
{
	const float color[4] = { r, g, b, a };
	std::copy( color, color + 4, g_State.m_flClearColor );
}

void Web_glViewport( GLint x, GLint y, GLsizei width, GLsizei height )
{
	const GLint viewport[4] = { x, y, width, height };
	std::copy( viewport, viewport + 4, s_Viewport );
	glViewport( x, y, width, height );
}

void Web_glClearDepth( GLclampd depth ) { glClearDepthf( depth ); }
void Web_glDepthRange( GLclampd zNear, GLclampd zFar ) { glDepthRangef( zNear, zFar ); }

static float ToLinear( float c ) { return c <= 0.04045f ? c / 12.92f : powf( ( c + 0.055f ) / 1.055f, 2.4f ); }
static float ToSRGB( float c ) { return c <= 0.0031308f ? c * 12.92f : 1.055f * powf( c, 1 / 2.4f ) - 0.055f; }

void Web_glClear( GLbitfield mask )
{
	Texture_t *pColor = ColorTarget( DrawFramebuffer() );
	ApplyFramebuffer( GL_DRAW_FRAMEBUFFER );
	if ( mask & GL_COLOR_BUFFER_BIT )
	{
		ApplyColorMask( pColor && pColor->m_bOpaque );
		float color[4];
		std::copy( g_State.m_flClearColor, g_State.m_flClearColor + 4, color );
		bool bEncode = g_State.m_bSRGBWrite && pColor && pColor->m_bHasSRGB, bStoredSRGB = pColor && pColor->m_bStoredSRGB;
		for ( int i = 0; i < 3 && bEncode != bStoredSRGB; i++ )
			color[i] = bStoredSRGB ? ToLinear( color[i] ) : ToSRGB( color[i] );
		glClearColor( color[0], color[1], color[2], color[3] );
	}
	glClear( mask );
}

// ---------------------------------------------------------------- draws

static bool PrepareDraw( int baseVertex )
{
	if ( !s_pProgram )
		return false;
	Texture_t *pColor = ColorTarget( DrawFramebuffer() );
	const bool *pMask = g_State.m_bColorMask;
	int outputMode = 0;
	if ( pColor && pColor->m_bHasSRGB && ( pMask[0] || pMask[1] || pMask[2] ) && pColor->m_bStoredSRGB != g_State.m_bSRGBWrite )
	{
		// blending has to happen in the encoding that the game writes. without it the shader can convert
		if ( s_nSwitches & 1 )
			SwitchEncoding( *pColor, true );
		else
			outputMode = pColor->m_bStoredSRGB ? 1 : 2;
	}
	ApplyFramebuffer( GL_DRAW_FRAMEBUFFER );
	ApplyColorMask( pColor && pColor->m_bOpaque );

	GLenum alphaFunc = g_State.m_bAlphaTest ? g_State.m_alphaFunc : GL_ALWAYS;
	RealProgram_t *&pEntry = s_pProgram->m_real[alphaFunc];
	if ( !pEntry || !pEntry->m_bReady )
	{
		CWait wait( WAIT_SHADERS );
		double start = emscripten_get_now();
		if ( !pEntry )
		{
			pEntry = StartReal( *s_pProgram, alphaFunc );
			s_Started.push_back( { s_pProgram->m_name, alphaFunc } );
		}
		// a part of the world that appears a moment late disturbs less than a frozen game. the first frame of a level waits
		// for everything, and so do draws that fill the screen
		if ( !IsDone( pEntry->m_name, false ) && s_nSwitches & DEPTH_TEST && start - s_flFrameStart < 100 )
		{
			// without a way to ask, programs finish in order. this one is wanted now, not after all that wait for a first draw
			if ( !g_bParallelCompile )
			{
				auto wanted = std::find( s_Started.begin(), s_Started.end(), std::make_pair( s_pProgram->m_name, alphaFunc ) );
				if ( wanted != s_Started.end() )
					std::rotate( s_Started.begin(), wanted, wanted + 1 );
			}
			g_GLStats.m_nSkipped++;
			return false;
		}
		FinishReal( *s_pProgram, *pEntry, alphaFunc );
		g_GLStats.m_nPrograms++;
		double elapsed = emscripten_get_now() - start;
		g_GLStats.m_flPrograms += elapsed;
		g_GLStats.m_flLongestProgram = std::max( g_GLStats.m_flLongestProgram, elapsed );
	}
	RealProgram_t &real = *pEntry;
	if ( &real != s_pReal || !s_bRealBound )
		glUseProgram( real.m_name );
	s_pReal = &real;
	s_bRealBound = true;

	const Shader_t &vertex = *s_pProgram->m_pVertex, &fragment = *s_pProgram->m_pFragment;
	int samplerModes[2] = {};
	for ( uint32_t left = fragment.m_samplers; left; left &= left - 1 )
	{
		int unit = __builtin_ctz( left ), target = fragment.m_samplerTarget[unit];
		BindForDraw( unit, target );
		Texture_t *pTexture = BoundTexture( unit, target );
		if ( pTexture && pTexture->m_bHasSRGB && pTexture->m_bDecode != pTexture->m_bStoredSRGB )
			samplerModes[pTexture->m_bStoredSRGB] |= 1 << unit;
	}
	for ( uint32_t left = fragment.m_shadowSamplers; left; left &= left - 1 )
		BindForDraw( __builtin_ctz( left ), TARGET_2D );
	g_GLStats.m_nShaderDecodes += samplerModes[0] || samplerModes[1];

	const GLint *pLocations = real.m_locations;
	SendFloats( pLocations[U_VC], real.m_vc, s_VC, std::min( vertex.m_nFloats, 256 ) );
	SendFloats( pLocations[U_BONES], real.m_bones, s_Bones, std::min( vertex.m_nBones, 256 ) );
	SendFloats( pLocations[U_PC], real.m_pc, s_PC, std::min( fragment.m_nFloats, 256 ) );
	SendFloats( pLocations[U_SCREEN], &real.m_screen, &s_pProgram->m_screen, 1 );
	float clip[2][4] = {};
	for ( int i = 0; i < 2; i++ )
	{
		// mesa's software drawing also cuts at planes that are off
		if ( g_State.m_bClip[i] )
			std::copy_n( g_State.m_flClip[i], 4, clip[i] );
	}
	SendFloats( pLocations[U_CLIP], real.m_clip, clip, 2 );
	SendBools( real.m_bools, real.m_nBoolValues, s_nBools );
	SendBools( real.m_fbools, real.m_nFBoolValues, s_nFBools );
	SendInt( pLocations[U_INT0], real.m_nInt0, s_nInt0 );
	SendInt( pLocations[U_BLUEFIRST], real.m_nBlueFirst, s_nBlueFirst & s_nEnabled );
	SendInt( pLocations[U_OUTPUTMODE], real.m_nOutputMode, outputMode );
	if ( pLocations[U_ALPHAREF] >= 0 && real.m_flAlphaRef != g_State.m_flAlphaRef )
		glUniform1f( pLocations[U_ALPHAREF], real.m_flAlphaRef = g_State.m_flAlphaRef );
	if ( pLocations[U_SAMPLERMODES] >= 0 && memcmp( real.m_samplerModes, samplerModes, sizeof( samplerModes ) ) )
	{
		memcpy( real.m_samplerModes, samplerModes, sizeof( samplerModes ) );
		glUniform2iv( pLocations[U_SAMPLERMODES], 1, samplerModes );
	}

	ApplyAttributes( baseVertex );
	return true;
}

void Web_glDrawRangeElementsBaseVertex( GLenum mode, GLuint, GLuint, GLsizei count, GLenum type, const GLvoid *pIndices, GLenum baseVertex )
{
	if ( !PrepareDraw( baseVertex ) )
		return;
	pIndices = ApplyIndices( count, type, pIndices );
	glDrawElements( mode, count, type, pIndices );
	if ( g_State.m_bAlphaTest )
		CountPixels( mode, count, type, pIndices );
	g_GLStats.m_nDraws++;
	g_GLStats.m_nIndices += count;
}

// togl calls this only to push a new texture to the graphics card early
void Web_glDrawRangeElements( GLenum, GLuint, GLuint, GLsizei, GLenum, const GLvoid * ) {}

// ---------------------------------------------------------------- copies

void CopyRect( GLuint source, const float *pSourceRect, const int *pDestRect, bool bSmooth, CopyMode_t mode, bool bKeepAlpha )
{
	static GLuint s_Program;
	static GLint s_nFrom, s_nMode;
	if ( !s_Program )
	{
		GLuint vertex = Compile( GL_VERTEX_SHADER, "#version 300 es\nuniform vec4 from;\nout vec2 at;\nvoid main()\n{\n"
			"vec2 corner = vec2( gl_VertexID & 1, gl_VertexID >> 1 );\nat = mix( from.xy, from.zw, corner );\n"
			"gl_Position = vec4( corner * 2.0 - 1.0, 0.0, 1.0 );\n}\n" );
		GLuint fragment = Compile( GL_FRAGMENT_SHADER, "#version 300 es\nprecision highp float;\nuniform sampler2D picture;\nuniform int mode;\nin vec2 at;\nout vec4 color;\n"
			"void main()\n{\ncolor = texture( picture, at );\nvec3 c = clamp( color.rgb, 0.0, 1.0 );\n"
			"if ( mode == 1 ) color.rgb = mix( pow( ( c + 0.055 ) / 1.055, vec3( 2.4 ) ), c / 12.92, lessThanEqual( c, vec3( 0.04045 ) ) );\n"
			"if ( mode == 2 ) color.rgb = mix( 1.055 * pow( c, vec3( 1.0 / 2.4 ) ) - 0.055, c * 12.92, lessThanEqual( c, vec3( 0.0031308 ) ) );\n}\n" );
		s_Program = glCreateProgram();
		glAttachShader( s_Program, vertex );
		glAttachShader( s_Program, fragment );
		glLinkProgram( s_Program );
		s_nFrom = glGetUniformLocation( s_Program, "from" );
		s_nMode = glGetUniformLocation( s_Program, "mode" );
	}
	static GLuint s_Samplers[2];
	if ( !s_Samplers[0] )
	{
		glGenSamplers( 2, s_Samplers );
		for ( int i = 0; i < 2; i++ )
		{
			glSamplerParameteri( s_Samplers[i], GL_TEXTURE_MIN_FILTER, i ? GL_LINEAR : GL_NEAREST );
			glSamplerParameteri( s_Samplers[i], GL_TEXTURE_MAG_FILTER, i ? GL_LINEAR : GL_NEAREST );
			glSamplerParameteri( s_Samplers[i], GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE );
			glSamplerParameteri( s_Samplers[i], GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE );
		}
	}

	SuspendState();
	SetMask( bKeepAlpha ? 7 : 15 );
	glUseProgram( s_Program );
	s_bRealBound = false;
	// a rectangle that runs backwards flips the picture
	float from[4] = { pSourceRect[0], pSourceRect[1], pSourceRect[2], pSourceRect[3] };
	int to[4] = { pDestRect[0], pDestRect[1], pDestRect[2], pDestRect[3] };
	for ( int i = 0; i < 2; i++ )
	{
		if ( to[i] > to[i + 2] )
		{
			std::swap( to[i], to[i + 2] );
			std::swap( from[i], from[i + 2] );
		}
	}
	glUniform4fv( s_nFrom, 1, from );
	glUniform1i( s_nMode, mode );
	glViewport( to[0], to[1], to[2] - to[0], to[3] - to[1] );
	BindReal( 0, TARGET_2D, source );
	glBindSampler( 0, s_Samplers[bSmooth] );
	SetEnabled( 0 );
	glDrawArrays( GL_TRIANGLE_STRIP, 0, 4 );
	glBindSampler( 0, 0 );
	RestoreState();
}

void DrawShareBits( GLuint picture, int level, const GLuint *pQueries )
{
	static GLuint s_Program, s_Framebuffer;
	static GLint s_nLevel, s_nBit;
	if ( !s_Program )
	{
		s_Program = glCreateProgram();
		glAttachShader( s_Program, Compile( GL_VERTEX_SHADER, "#version 300 es\nvoid main()\n{\n"
			"gl_Position = vec4( vec2( gl_VertexID & 1, gl_VertexID >> 1 ) * 4.0 - 1.0, 0.0, 1.0 );\n}\n" ) );
		glAttachShader( s_Program, Compile( GL_FRAGMENT_SHADER, "#version 300 es\nprecision highp float;\nprecision highp int;\n"
			"uniform highp sampler2D picture;\nuniform int level;\nuniform int bit;\nuniform float one;\nout vec4 color;\nvoid main()\n{\n"
			"int share = int( clamp( texelFetch( picture, ivec2( 0 ), level ).a, 0.0, 1.0 ) * one + 0.5 );\n"
			"if ( ( share >> bit & 1 ) == 0 ) discard;\ncolor = vec4( 1.0 );\n}\n" ) );
		glLinkProgram( s_Program );
		s_nLevel = glGetUniformLocation( s_Program, "level" );
		s_nBit = glGetUniformLocation( s_Program, "bit" );
		GLuint renderbuffer;
		glGenRenderbuffers( 1, &renderbuffer );
		glBindRenderbuffer( GL_RENDERBUFFER, renderbuffer );
		glRenderbufferStorage( GL_RENDERBUFFER, GL_RGBA8, 1, 1 );
		glGenFramebuffers( 1, &s_Framebuffer );
		glBindFramebuffer( GL_FRAMEBUFFER, s_Framebuffer );
		glFramebufferRenderbuffer( GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_RENDERBUFFER, renderbuffer );
	}
	SuspendState();
	SetMask( 15 );
	SetEnabled( 0 );
	glBindFramebuffer( GL_FRAMEBUFFER, s_Framebuffer );
	glUseProgram( s_Program );
	s_bRealBound = false;
	glUniform1i( s_nLevel, level );
	glUniform1f( glGetUniformLocation( s_Program, "one" ), 1 << ( SHARE_BITS - 1 ) );
	glViewport( 0, 0, 1, 1 );
	BindReal( 0, TARGET_2D, picture );
	for ( int i = 0; i < SHARE_BITS; i++ )
	{
		glUniform1i( s_nBit, i );
		glBeginQuery( GL_ANY_SAMPLES_PASSED, pQueries[i] );
		glDrawArrays( GL_TRIANGLES, 0, 3 );
		glEndQuery( GL_ANY_SAMPLES_PASSED );
	}
	RestoreState();
	ForgetRealFramebuffers();
}
