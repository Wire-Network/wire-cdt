// Pins the ABI type names abigen gives sysio::public_key and sysio::signature, whose BLS alternatives are
// sysio::shared_bytes holders: action parameters, a vector of keys, and a struct field (key_weight) all stay
// "public_key" / "signature". The action body compares keys, so the WASM build instantiates their comparisons.
#include <sysio/crypto.hpp>
#include <sysio/producer_schedule.hpp>
#include <sysio/sysio.hpp>

#include <set>
#include <vector>

using namespace sysio;

class [[sysio::contract]] crypto_key_types : public contract {
public:
   using contract::contract;

   [[sysio::action]]
   void setkeys( const public_key& key, const signature& sig, const std::vector<public_key>& keys,
                 const std::vector<key_weight>& weights ) {
      const std::set<public_key> unique_keys( keys.begin(), keys.end() );
      check( unique_keys.size() == keys.size(), "duplicate key" );
      check( unique_keys.count( key ) == 0, "key already listed" );
      check( sig != signature{}, "empty signature" );
      check( weights.empty() || weights.front().key != key, "key weighted twice" );
   }
};
