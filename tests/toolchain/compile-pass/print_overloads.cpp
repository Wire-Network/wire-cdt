// Calls of sysio::print that are not all print_fmt arguments: a type whose print() is a free function in its own
// namespace, as a template and not, and scalar bit-fields, which cannot bind to a reference.
#include <sysio/sysio.hpp>

#include <cstdint>

namespace money {
   struct fee { uint64_t value; };
   inline void print( const fee& f ) { sysio::print_fmt( "{} units", f.value ); }

   // Its template argument also makes sysio an associated namespace.
   template <typename Tag>
   struct tagged { uint64_t value; };
   template <typename Tag>
   inline void print( const tagged<Tag>& t ) { sysio::print_fmt( "<{}>", t.value ); }
}

struct with_member {
   void print() const { sysio::print_fmt( "member" ); }
};

struct flags {
   uint32_t state : 3;
   int32_t  delta : 5;
   bool     set   : 1;
};

extern "C" void apply( uint64_t a, uint64_t b, uint64_t ) {
   const money::fee fee{ a };
   money::fee       mutable_fee{ b };
   sysio::print( "fee=", fee );
   sysio::print( "fee=", mutable_fee, " and ", money::fee{ a } );
   sysio::print( money::tagged<sysio::name>{ a }, "tagged" );
   sysio::print( "m=", with_member{}, fee );
   sysio::print( with_member{} );

   flags f{};
   f.state = a & 7;
   sysio::print( f.state );
   sysio::print( f.delta );
   sysio::print( f.set );

   sysio::print( a );
   sysio::print( static_cast<unsigned __int128>( b ) );
   sysio::print( 1.5L );
   sysio::print( "text" );
   sysio::print( sysio::name{ a } );
}
