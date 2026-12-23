# Migrating a Contract from an Antelope Chain to Wire

For developers arriving with a working contract from EOS, Telos, WAX, Jungle, or any other
Antelope-family chain. It covers what to install, what to change in the source, and — the part that
surprises people — why the contract, not the user, is the one that has to be provisioned before
ordinary calls will go through.

Wire is Antelope-derived. The account model, permissions, actions, inline actions, notifications,
ABIs, `check()`, `name`, `asset`, `symbol`, `time_point`, the cryptographic intrinsics and the
serialization format are all the ones you already know. Three things are genuinely different:

| What | Size of the job |
|---|---|
| **Every `eosio` identifier is spelled `sysio`** | Mechanical. One `sed` pass over the source. |
| **The legacy `db_*_i64` table store no longer exists** | Small: `sysio::multi_index` is a compatibility shim over the new KV store, so your table declarations carry over. Expect an `it++` → `++it` sweep and edits where queries take an explicit template argument, and note that RAM sizing and client-side `get_table_rows` calls both change. |
| **The contract is billed for CPU, NET, and RAM — by default, not the signer** | One decision, and often one line: where your contract bills RAM. Everything else follows from it. A signer *can* still volunteer to pay, by opting in with the reserved `sysio.payer` permission — but that is the exception, not how ordinary traffic works. |

Plus a short list of Antelope features Wire does not carry: deferred transactions and two
permission intrinsics. See [Features with no Wire equivalent](#features-with-no-wire-equivalent).

---

## Contents

- [Getting started on Wire](#getting-started-on-wire)
- [Step 1 — rename `eosio` to `sysio`](#step-1--rename-eosio-to-sysio)
- [Step 2 — storage](#step-2--storage)
- [Step 3 — resources: the contract pays](#step-3--resources-the-contract-pays)
- [Step 4 — host functions added and removed](#step-4--host-functions-added-and-removed)
- [Features with no Wire equivalent](#features-with-no-wire-equivalent)
- [Worth adopting once the port works](#worth-adopting-once-the-port-works)
- [Porting checklist](#porting-checklist)
- [Further reading](#further-reading)

---

## Getting started on Wire

### Install the toolchain

Wire CDT replaces `eosio.cdt` / `cdt`. It is a self-contained toolchain — its own LLVM 18, its own
libc and libc++, the WASM contract library, and the CMake package.

> **Before you install:** the Wire CDT packages deliberately supersede a package named `cdt`, so
> installing one can *remove* a package-managed AntelopeIO CDT rather than sit beside it. A
> manually installed copy is not removed and will still collide on `cdt-cpp`, `cdt-cc`, `cdt-ld`
> and `cdt-init` — `type -a cdt-cpp` shows every candidate.

There is no usable release yet: the published `v1.0.0` is missing ABI and storage fixes this guide
assumes, and reports the same version string as `master`, so a version check cannot tell them
apart. Build and install from `master` per [BUILD.md](../BUILD.md), which covers the packages, the
portable tarball, and consuming a build tree directly without installing.

Install **both** components — the guide's [native-testing path](#test-without-a-chain) needs what
`wire-cdt-dev` carries — and add `jq`, which [Step 1](#step-1--rename-eosio-to-sysio) uses for the
ABI diff.

Everything below assumes the deb/rpm layout, where the `cdt-*` entry points are on `PATH` and
`find_package(cdt)` resolves with no configuration. On the portable tarball neither is true; see
BUILD.md for what to do instead.

Verify:

```bash
cdt-cpp --version
```

Tool-name mapping, if you have scripts to update:

| Antelope | Wire |
|---|---|
| `eosio-cpp` / `cdt-cpp` | `cdt-cpp` |
| `eosio-cc` / `cdt-cc` | `cdt-cc` |
| `eosio-ld` / `cdt-ld` | `cdt-ld` |
| `eosio-abidiff` | `cdt-abidiff` |
| `eosio-init` | `cdt-init` |
| `eosio-wast2wasm` / `eosio-wasm2wast` | `cdt-wast2wasm` / `cdt-wasm2wast` |
| `eosio-pp` | `sysio-pp` (also aliased `cdt-pp`) |
| `find_package(eosio.cdt)` | `find_package(cdt)` — **not** `sysio.cdt`, which does not exist |
| `${EOSIO_CDT_ROOT}` | `${CDT_ROOT}` |

`cleos` becomes `clio`, `nodeos` becomes `nodeop`, and `keosd` becomes `kiod`.

### Create a project

```bash
cdt-init -project=mycontract          # add -path=<dir> to place it elsewhere
cd mycontract/build && cmake .. && make
```

`cdt-init` scaffolds `src/`, `include/`, `ricardian/`, `build/` and a CMake project that already
calls `find_package(cdt)` and `add_contract`. `-bare` skips the directories and the CMake
files, emitting four files into the project root: `<name>.hpp`, `<name>.cpp`,
`<name>.contracts.md` and `README.txt`.

The generated skeleton is the familiar shape, with `sysio` in place of `eosio`:

```cpp
#include <sysio/sysio.hpp>
using namespace sysio;

CONTRACT mycontract : public contract {
   public:
      using contract::contract;

      ACTION hi( name nm );

      using hi_action = action_wrapper<"hi"_n, &mycontract::hi>;
};
```

### Build an existing contract

Through CMake — the macro signature is unchanged from `eosio.cdt`:

```cmake
find_package(cdt)

add_contract( mycontract mycontract mycontract.cpp )
target_include_directories( mycontract PUBLIC ${CMAKE_SOURCE_DIR}/../include )
target_ricardian_directory( mycontract ${CMAKE_SOURCE_DIR}/../ricardian )
```

Or directly:

```bash
cdt-cpp -abigen ../src/mycontract.cpp -o mycontract.wasm -I ../include/
```

Both produce `mycontract.wasm` and `mycontract.abi`. The generated `.actions.cpp`, `.dispatch.cpp`
and `.desc` sidecars are build products — do not commit them.

### Test without a chain

Wire CDT compiles contracts to native host code with mockable intrinsics, so you can unit-test and
run them under `gdb`/`lldb` before you have an account anywhere. See
[Native Tester and Compilation](native-tester-compilation.md).

### Get an account, and provision the contract

On a shared Wire network, accounts are not created by ordinary accounts — `sysio.roa::newuser`
is the supported flow and is restricted to registered tier-1 node owners. On a local dev chain you
control the privileged `sysio` account, so the familiar form works:

```bash
owner_key=SYS6MRy...      # your account's public keys
active_key=SYS6MRy...
clio create account sysio mycontract "$owner_key" "$active_key"
```

**A new account holds zero CPU and zero NET.** For a user account that does not matter — see
[Step 3](#step-3--resources-the-contract-pays). For the account that will *hold your contract* it is
fatal, because on Wire the contract is the payer. Before an ordinary caller can reach it, a node
owner must issue it a policy:

```bash
nodeowner=wirenodeown     # the tier-1 node owner issuing the policy
gen=1                     # the generation that issuer is registered in -- see below
clio push action sysio.roa addpolicy \
  "{\"owner\":\"mycontract\",\"issuer\":\"${nodeowner}\",\"net_weight\":\"0.1000 SYS\",\"cpu_weight\":\"0.1000 SYS\",\"ram_weight\":\"1.0000 SYS\",\"time_block\":0,\"network_gen\":${gen}}" \
  -p "${nodeowner}@active"
```

`gen` is the **network generation the issuer is registered in**, not a constant. `addpolicy`
opens `nodeowners` scoped to the generation you pass and requires the issuer to be present there, so
hard-coding `0` fails once the network has rolled over — or, worse, draws against an older
generation's allocation. Read the current generation from the `roastate` singleton and confirm the
issuer appears in that generation's `nodeowners`:

```bash
clio get table sysio.roa roastate                          # network_gen
clio get table sysio.roa nodeowners --limit 100            # first page; follow next_key
```

`nodeowners` is scoped by generation and keyed by owner, but **do not pass `-S <gen>`**. CDT declares
every scoped table's scope as a `name`, and the chain honours that: it tries `name(scope)` first
and only falls back to a plain integer when that throws. `1`-`5` are valid `name` characters, so
`-S 1` is read as the name `"1"` — 576460752303423488 — and the query returns `{"rows":[]}`, which
reads as "your issuer is not a node owner" when it means "you asked for the wrong scope".
Generations containing a `0` or a `6`-`9` happen to work, because `name()` rejects those
characters and the integer fallback runs. Omitting `-S` iterates every scope; read `network_gen`
off each row.

`clio get table` pages: it returns at most `--limit` rows (default 50) plus `more` and `next_key`.
A generation can hold far more node owners than one page, and omitting `-S` walks every
generation's scope as well, so follow `next_key` until `more` is `false` before concluding the
issuer is absent — a miss on the first page proves nothing.

Without it, an ordinary contract-paid call fails with
`account mycontract net usage is too high: 132 > 0` — which looks like a broken contract and is not
one. "Ordinary" is the operative word: because billing keys on the payer alone, a caller that names
itself with `sysio.payer` (see [Step 3](#step-3--resources-the-contract-pays)) pays for the action
itself and never consults the contract's zero CPU and NET. So an unprovisioned contract is
unreachable by default, not universally inert — a provisioned caller or relayer can still drive it.

That escape hatch covers bandwidth only. RAM the contract bills to **itself** still comes out of the
contract's own quota, so a contract with no policy can be driven only as far as its first write to
its own tables.

### Deploy

```bash
clio set contract mycontract ./build/mycontract -p mycontract@active
```

`setcode` bills code RAM at **ten times** the WASM size (`setcode_ram_bytes_multiplier`); `setabi`
is billed 1× on the ABI bytes; and a first deployment also pays a one-time 152-byte
`account_metadata_object` row. Size the RAM side of the policy from all three, or `clio set
contract` fails part-way through.

---

## Step 1 — rename `eosio` to `sysio`

There are **no `eosio::` compatibility aliases**. Every identifier changes, and the compiler will
find each one for you.

| Antelope | Wire |
|---|---|
| `#include <eosio/eosio.hpp>` | `#include <sysio/sysio.hpp>` |
| `namespace eosio` | `namespace sysio` |
| `eosio::name`, `eosio::asset`, `eosio::check`, … | `sysio::name`, `sysio::asset`, `sysio::check`, … |
| `[[eosio::contract]]` / `action` / `table` / `on_notify` / `ignore` / `ricardian` / `read_only` | `[[sysio::…]]`, same spellings after the namespace |
| `[[eosio::wasm_entry]]` / `wasm_import` / `wasm_action` / `wasm_notify` / `wasm_abi` | `[[sysio::…]]` |
| `EOSIO_DISPATCH` | `SYSIO_DISPATCH` |
| `EOSLIB_SERIALIZE` | `SYSLIB_SERIALIZE` |
| `EOSLIB_SERIALIZE_DERIVED` | `SYSLIB_SERIALIZE_DERIVED` |
| `eosio_assert(test, msg)` (C API) | `sysio::check(test, msg)`; see [Step 4](#step-4--host-functions-added-and-removed) |
| `eosio_exit` | `sysio_exit` |
| `CONTRACT` / `ACTION` / `TABLE` | unchanged (they expand to the `sysio` attributes) |

A first pass that gets nearly all of it:

```bash
# GNU sed only. On macOS: `brew install gnu-sed` and use `gsed`. `sed -i ''` alone is not
# enough -- macOS sed supports neither `\b` nor `\|` without REG_ENHANCED, and treats each as
# the escaped character taken literally. So `\beosio\b` matches "beosiob" and the
# `\(assert\|...\)` group matches the literal text "assert|assert_message|...". Neither
# errors; both simply rename nothing, which is why this is worth stating.
grep -rl 'eosio\|EOSIO\|EOSLIB' src include \
  | xargs sed -i -e 's/\beosio\b/sysio/g' \
                 -e 's/\beosio_\(assert\|assert_message\|assert_code\|exit\)\b/sysio_\1/g' \
                 -e 's/\bEOSIO_/SYSIO_/g' \
                 -e 's/\bEOSLIB_/SYSLIB_/g'
```

The second expression is not redundant. `_` is a word character, so `\beosio\b` finds no boundary
in `eosio_assert` and leaves the whole C API — `eosio_assert`, `eosio_assert_message`,
`eosio_assert_code`, `eosio_exit` — untouched. They are named explicitly instead. Wire's asserts take no
condition, though, and `sysio_assert` does not exist, so the renamed calls still fail to compile: turn each into
`sysio::check(test, msg)` or `sysio::check(test, code)` (see [Step 4](#step-4--host-functions-added-and-removed)).

Review the diff before trusting it: a `sed` this broad will also rewrite `eosio.token` to
`sysio.token` inside string literals and `"eosio"_n` to `"sysio"_n`. On Wire those renames are
usually correct — the system account is `sysio` and the token contract is `sysio.token` — but the
account names in *your* contract's own tables and constants are yours to decide. Whatever the
recipe misses, the compiler will name for you: with no `eosio` compatibility aliases, every
survivor is an error with a file and line.

### The ABI

The generated ABI's version string changes from `eosio::abi/1.x` to **`sysio::abi/1.2`** — or
**1.3** for a contract using protobuf actions, which the ABI needs in order to carry the
`protobuf_types` section. Table
entries carry `table_id`, a Wire addition that is the table's on-chain identity. `key_names` and
`key_types` are original EOSIO `table_def` fields; what changed is that Wire populates them to
describe the key layout:

```json
{
   "name": "accounts",
   "type": "account",
   "index_type": "i64",
   "key_names": ["scope", "primary_key"],
   "key_types": ["name", "uint64"],
   "table_id": 25660
}
```

`cdt-abidiff` shows this change. For a check that does not depend on the toolchain, normalize and
diff the JSON directly:

```bash
jq -S . old.abi > /tmp/old.json && jq -S . new.abi > /tmp/new.json && diff -u /tmp/old.json /tmp/new.json
```

On a current CDT the tool compares every section of the document: `version` (as the full string,
so `eosio::abi/1.2` and `sysio::abi/1.2` differ), `structs`, `types`, `actions`, `tables` (all of
the metadata above, secondary indices included), `ricardian_clauses`, `enums`, `protobuf_types`,
`variants`, `action_results`, `error_messages` and `abi_extensions`.

---

## Step 2 — storage

### The legacy database is gone

The `db_store_i64` / `db_find_i64` / `db_idx64_*` / `db_idx128_*` / `db_idx256_*` /
`db_idx_double_*` / `db_idx_long_double_*` intrinsics do not exist on Wire. The chain exports none
of them, so a call to one fails the link however the intrinsic was declared. A plain `extern "C"`
declaration fails in wasm-ld — `wasm-ld: undefined symbol: db_store_i64`. One carrying
`__attribute__((sysio_wasm_import))`, which is how `<sysio/db.h>` declared them, emits an explicit
WASM import, which cdt-ld refuses —
`cdt-ld: error: <contract>.wasm imports env.db_store_i64, which is not a chain host function`.
`<sysio/db.h>` is a stub that forwards to `<sysio/kv.h>`. Contract state lives in a key-value store
addressed by a compile-time `table_id`.

Code that called those intrinsics directly must be rewritten. Code that used `multi_index` — which
is nearly all of it — keeps its table declarations. What needs editing is the iterator sweep and
the query shapes below.

### `multi_index` still works

`sysio::multi_index` is a compatibility shim implemented over the KV intrinsics. It keeps
`emplace` / `modify` / `erase` / `find` / `require_find` / `get` / `lower_bound` / `upper_bound`,
`available_primary_key()`, `begin`/`end`/`cbegin`/`cend`/`rbegin`/`rend`, `indexed_by` +
`const_mem_fun` with up to 16 secondary indices, and object caching. `sysio::singleton` is likewise
preserved.

**The source change: postfix `++` and `--` on iterators are deleted.** Wire declares
`operator++(int)` and `operator--(int)` as `= delete` on both the primary and the secondary-index
iterator, so the classic loop stops compiling:

```cpp
for (auto it = idx.begin(); it != idx.end(); it++)   // error: overload resolution selected deleted operator '++'
for (auto it = idx.begin(); it != idx.end(); ++it)   // rewrite to this
```

Postfix has to copy the iterator, and copying a KV iterator duplicates a host-side handle — too
expensive to do once per loop step. The sweep is mechanical: `it++` → `++it`, `it--` → `--it`.

**The compiler does not find every one.** The iterator from `rbegin()` keeps its postfix operators,
so upstream's reverse loops still compile, and a reverse loop using `rit++` makes exactly the copy
the deletion exists to prevent. Grep those by hand.

**A declared `std::reverse_iterator` stops compiling.** `const_reverse_iterator` is its own class on
Wire, so `std::reverse_iterator<table_type::const_iterator> r = t.rbegin();` fails with `no viable
conversion`, and `iterator_type` is gone. Declare it `auto` or `table_type::const_reverse_iterator`.

**A reverse iterator no longer follows the table, and this one compiles.** `std::reverse_iterator`
holds the row past the one it reads and works the row out on every read, so erasing `*rit` left `rit`
good and reading the row before. Wire's holds the row it reads and stays there:

```cpp
while (rit != t.rend()) t.erase(*rit);   // second pass aborts: cannot use an iterator after erasing its row
t.erase(*rit); auto id = rit->id;        // aborts the same way, as does copying rit: rit.base(), rit++
t.erase(*rit); ++rit;                    // reaches the row before, which upstream skips
```

Rebuild the iterator from the result of `erase` where you need to carry on:
`rit = table_type::const_reverse_iterator(t.erase(--rit.base()));`. Grep these by hand too: a reverse
loop that erases or emplaces is the case to read. A row emplaced past the position is not seen.

**A secondary iterator steps from its old key after a `modify` moves that key.** It reads the new
value, but `++` and `--` start from the old position, where upstream's iterator moved with the entry.
Find the row again to step from its new position.

**The row type must be default-constructible, and one common shape breaks that without looking
like it.** A default member initializer is parsed in a complete-class context — deferred until the
enclosing class is finished — so the row is not yet default-constructible while the compiler is
still inside that class. This fails:

```cpp
class [[sysio::contract]] mycontract : public contract {
   struct [[sysio::table("data")]] rec {
      uint64_t id = 0;                       // ← default member initializer
      ...
   };
   using tables = multi_index<"mytable"_n, rec, ...>;
   tables tbl;                               // ← forces instantiation HERE
   //  error: static assertion failed ... 'std::is_default_constructible_v<mycontract::rec>'
```

It needs **all three** — row struct nested in the contract, a default member initializer, and the
table held as a data member. Remove any one: construct the table inside the action (smallest
change), move the row struct out of the contract class, or drop the initializers and zero the
fields in the `emplace` lambda. The diagnostic names the row type rather than the initializer, so
it is worth recognising.

**A bare `[[sysio::table]]` contributes no ABI entry of its own.** The name, the `table_id` and
the key layout all come from whatever `multi_index` or `kv::table` instantiates the struct. A
struct annotated but never instantiated therefore gets no entry at all. Giving the attribute an
explicit name — `[[sysio::table("accounts")]]` — is clearer regardless.

Two behaviours that a port depends on match upstream:

- **A duplicate primary key aborts.** `emplace` rejects a key that already exists, as `db_store_i64`
  did on Antelope, so a contract that relied on that failure keeps failing loudly instead of
  silently overwriting the row.
- **`lower_bound` / `upper_bound` accept a `name`** as well as a `uint64_t`, so a table keyed on
  `name` reads as it does upstream. (Taking the bare address of either — `&table_type::lower_bound`
  — does not compile here, because they are an overload set, and does not compile upstream
  either, because upstream's are member templates whose parameter cannot be deduced. A named
  `static_cast<table_type::const_iterator (table_type::*)(uint64_t) const>(&table_type::lower_bound)`
  resolves one on Wire.)

The same change makes `emplace`, `modify` and `erase` abort when the handle's code is not the
receiving account, again matching upstream. If your port constructs a table handle on another
contract's account, it must be read-only.

**This reaches `sysio::singleton` too.** `singleton` is an alias for `kv_singleton`, which holds a
`kv_multi_index` as its storage, and `get_or_create`, `set` and `remove` all mutate through it — so
a singleton handle constructed on another account's code is read-only on the same terms as a table
handle.

Your singletons appear in the ABI, as they do upstream.

Secondary key types carried over: `uint64_t`, `uint128_t`, `double`, `long double` and
`checksum256` — the same five upstream supports, and the same five `multi_index` enforces. A sixth
is a compile error rather than a key that iterates in its byte order, which your port cannot hit:
upstream's own ceiling is these five `db_idx*` families.

Iteration order is `memcmp` order over a big-endian encoding — with an additional sign-flip
transform for `double` and `long double`, so negatives order correctly — and the **integer** types
sort exactly as they did.

Writing *new* Wire code and want a wider key? `kv::table`'s `kv::index` takes narrow integers,
`name` and composite structs, encoding them through `be_key_stream` — the same encoding the chain
uses to build `get_table_rows` bounds, so the index stays queryable by name over RPC. See
[kv-multi-index.md](kv-multi-index.md) and [kv-table.md](kv-table.md).

**The floating types have two edge cases that do not carry over.** The legacy `idx_double` /
`idx_long_double` indices rejected NaN outright and folded `-0.0` onto `+0.0`, ordering keys that
compared equal by primary key. Wire's encoder is a pure bit transform — flip every bit when the
sign bit is set, otherwise flip the sign bit — which admits NaN and sends the two signed zeros to
distinct byte ranges (`-0.0` below `+0.0`). If your table can hold either value, iteration order
and `lower_bound` / `upper_bound` results can differ from Antelope. Ordinary finite non-zero keys
are unaffected.

A second constraint is **`std::is_trivially_copyable`**, not "has a serializer" — so `std::string`
and `std::vector` secondary keys are rejected even though CDT can serialize them. Both are checked
in `secondary_index_view` when `get_index<...>()` is instantiated, and the supported-type check
again on the write path, which `emplace` / `modify` / `erase` reach while maintaining secondary
entries — so an unsupported key is refused at the first query *or* mutator, and is never stored. A
variable-length key needs a fixed-width surrogate: hash it into a `checksum256`, or truncate to a
`uint64_t` and disambiguate collisions against the primary row.

What changed underneath, and where it shows:

| | Antelope | Wire |
|---|---|---|
| Primary row key | `(code, scope, table, primary_key)` | `table_id` + 16 bytes: `[scope:8B BE][pk:8B BE]` |
| Table identity | `name` embedded in the key | `table_id` (uint16, DJB2 over the 8 big-endian bytes of the table name's raw `uint64`) |
| Per-row RAM | `key_value_object`: 108 + value | `kv_object`: 112 + 16-byte key + value |
| RAM billing | per-row + per-index overhead, plus one 108-byte `table_id_object` per `(code, scope, table)` | no `table_id_object` — the `table_id` is a `uint16` on the row — but a higher per-row constant |
| `get_table_rows` response | bare value objects | `{key, value}` objects |

**Which direction RAM moves depends on your rows-per-scope ratio**, so re-size the policy from
your own tables rather than assuming either way. The `table_id_object` is billed per
`(code, scope, table)`, so a table with one row per scope — a token balance, a per-user
settings row, the most common Antelope shape — sheds a whole 108-byte object per scope and
comes out well ahead. A table with many rows in few scopes amortises that away and pays the
higher per-row constant instead. wire-sysio's own figures, for a 16-byte value:

| Shape | Antelope | `sysio::multi_index` | `kv::table` |
|---|---|---|---|
| One row per scope (token balance) | 232 | 144 (**−38%**) | 136 (**−41%**) |
| One row per scope + 1 index | 360 | 280 (−22%) | 264 (−27%) |
| Dense table, few scopes | 124 | 144 (**+16%**) | 136 (+10%) |
| Dense table + 1 index | 252 | 280 (+11%) | 264 (+5%) |

Estimated across EOS mainnet contracts the net effect is a 2–6% saving **excluding `xsat`**,
whose 345M `idx256` entries dominate the secondary-index population. Including it, secondary
storage alone is break-even for `kv::table` and about 5% higher for `multi_index`, because
legacy's `index256_object` stores its 32-byte key inline while KV always pays a `shared_blob`
offset pointer. Both populations, and the snapshot they come from, are in
[kv-ram-billing.md](https://github.com/Wire-Network/wire-sysio/blob/master/docs/kv-ram-billing.md).

The response-shape change is the one that reaches your front end. `index_position` becomes
`index_name` (which accepts names *or* the old numbers), and `key_type`, `encode_type` and
`table_key` are no longer needed — old parameters are ignored rather than rejected, so simple
existing queries keep working. See
[get-table-rows-api.md](https://github.com/Wire-Network/wire-sysio/blob/master/docs/get-table-rows-api.md).

### Storage APIs available to a port

You do not have to move off `multi_index` to ship. When you are ready, Wire adds three
purpose-built types:

| Type | Use | Header |
|---|---|---|
| [`kv::table`](kv-table.md) | Multiple rows, user-defined key struct, optional secondary indices | `<sysio/kv_table.hpp>` |
| [`kv::scoped_table`](kv-scoped-table.md) | Same scope semantics as `multi_index`, byte-identical primary keys, no object-cache overhead | `<sysio/kv_scoped_table.hpp>` |
| [`kv::global`](kv-global.md) | One value per contract — config, counters | `<sysio/kv_global.hpp>` |

`kv::scoped_table` is the natural landing place for a ported `multi_index` table: identical scoping,
identical key bytes, less overhead. The full comparison and a step-by-step conversion are in the
[KV Storage Guide](kv-storage-guide.md).

Table names are no longer confined to what `sysio::name` holds. The `_i` literal hashes the
identifier instead, so longer names work, and the readable name then comes from the row's
`[[sysio::table("…")]]`. The alphabet, the length limits and their diagnostics are in
[What abigen describes, and what it refuses](abi-tables.md); the `_i` literal itself is in the
[KV Storage Guide](kv-storage-guide.md).

The part that catches a port: `_n` is not a fallback for a name it cannot spell. `"user_table"_n`
is a *compile* error rather than a rename, because `_` is not in the `_n` alphabet — `_i` is the
answer, at any length.

---

## Step 3 — resources: the contract pays

This is the part with no Antelope analogue, and the part that decides whether your ported contract
works at all.

**On Wire, the account billed for an action's CPU and NET is the contract that action invokes, not
the account that signed it.** An ordinary transaction names no payer, so the signer is neither
charged nor limit-checked *by consensus*. A user account with zero CPU, zero NET and no tokens can
call every provisioned contract on the network.

The qualifier matters. Objective billing keys on the payer and nothing else, so the signers' own
limits are never consulted — but a producer also runs **subjective** billing, which meters **each
top-level action's first authorizer** where that account is not the payer, and can refuse the
transaction when one of them has burned its subjective budget on earlier failures
(`Subjectively terminated trx ... Authorized account ... exceeded subjective CPU limit`). A
multi-action transaction therefore has as many candidates as it has distinct first authorizers, and
any one of them can stop it. That is node-local rather than consensus, and a spam control rather
than a charge, but "the signer is never metered" is too strong: an account that fails transactions
in a loop can be throttled.

Capacity reaches a contract as a **policy** — a grant of CPU, NET and RAM weight issued by a
registered node owner through the `sysio.roa` contract. A contract with no policy has nothing to pay
with, so ordinary calls into it fail.

The full model — policies, node-owner tiers, how weight becomes throughput, subjective billing, and
how it compares to staking, REX and PowerUp — is in wire-sysio's
[docs/roa-overview.md](https://github.com/Wire-Network/wire-sysio/blob/master/docs/roa-overview.md).
What follows is only what changes in *contract code*.

### The one mandatory source change: where you bill RAM

The Antelope idiom of naming the calling user as the RAM payer does not work on Wire:

```cpp
// Antelope — the user authorized the action, so the user pays for the row
_table.emplace( user, [&]( auto& row ) { ... } );
```

Wire rejects that transaction whatever policy the contract holds:

```
Requested payer alice did not authorize payment. Missing sysio.payer.
```

`apply_context::validate_account_ram_deltas` requires that a positive RAM delta billed to an account
*other than the executing contract* be backed by that account appearing in the action's
authorizations under the reserved **`sysio.payer`** permission. An ordinary `{alice, active}`
authorization does not satisfy it. (The bypass for `sysio.`-prefixed privileged contracts is
governance-granted and not a route an application can take.)

Two ways through, and it is a product decision rather than a technical one:

```cpp
// (a) The gasless path — the contract's policy covers the storage.
//     The caller's transaction is unchanged, and users stay free.
_table.emplace( get_self(), [&]( auto& row ) { ... } );

// (b) Keep billing the user. Requires the *client* to put {user, "sysio.payer"_n}
//     at index 0 of the action's authorizations, alongside a real permission it signs for.
_table.emplace( user, [&]( auto& row ) { ... } );
```

Option (b) has a consequence worth stating plainly: because `sysio.payer` must sit at **index 0**,
adding it also makes that user the CPU and NET payer for **that action** — so the user then needs
their own allocation. For the direct, top-level call shown above, there is no way to charge a user
for storage while the contract absorbs their bandwidth. Most ports want (a).

> **The separation is possible, but not at this level.** If the user pre-delegates a real permission
> to `<contract>@sysio.code`, the contract can send an *inline* action authorized
> `{user, sysio.payer}, {user, delegated}`. RAM validation reads the marker on the inline action, so
> the row bills to the user; objective CPU and NET are accounted only over the transaction's
> top-level actions, so the contract remains the bandwidth payer. It costs a persistent, up-front
> delegation from every user — not just a signature on the call — so it is an advanced pattern
> rather than an alternative to the two options above.

CDT has no helper for building the `sysio.payer` authorization; the client constructs it, as
`permission_level{ user, "sysio.payer"_n }` at position 0 with a real, signed permission of the same
actor also present on the action.

`same_payer` behaves as it always did: on `modify` it keeps the row's existing payer; on `emplace`
there is no existing payer to keep, so it is rejected — same as Antelope.

### Notification handlers

Inside an `[[sysio::on_notify]]` handler, `get_self()` is the *notified* contract, and that is the
account whose policy pays for any rows the handler writes. Billing RAM to any other account from a
notify context is refused outright (`unprivileged contract cannot increase RAM usage of another
account within a notify context`) — the same rule Antelope has. Bill to `get_self()`.

### Who pays for inline actions and notifications

CPU is metered per **top-level** action — timed across that action's entire execution, including
every inline action and notification handler it triggers — and billed to that top-level action's
payer. NET is likewise charged per top-level action, but not on the whole transaction's bytes:

```
overhead   = 16 + signatures + extensions + header      (whole transaction)
per_action = overhead / number_of_actions + 1           (integer division, then +1)

action NET = that action's own serialized billable size
           + per_action
```

The `+ 1` is unconditional, not a rounding step: consensus divides, then adds one. Where the
overhead divides evenly — every single-action transaction, for instance — that is one byte *more*
than a true ceiling, so the split over-bills by up to a byte per action rather than under-billing.
Immaterial for sizing, but it is the arithmetic, and `transaction.cpp` says as much.

Inline actions add no NET at all, because they never appear on the wire. Two consequences worth
designing around: **signatures cost NET**, so a co-signed action is dearer than a solo one; and
**batching amortizes the overhead**, so ten actions in one transaction cost less NET than ten
separate transactions.

So the payer of the top-level action absorbs the CPU of the whole call tree beneath it:

- A user calls **your** contract, which inlines `sysio.token::transfer`. Your contract is the
  top-level payer, so **your** policy pays for the transfer's execution too.
- Another contract's action inlines into yours. **Their** contract is the top-level payer, so their
  policy pays for your code running.
- A contract notifies your `on_notify` handler. The top-level payer pays your handler's CPU; your
  own policy covers only the RAM your handler writes.

**Only CPU has that property.** A contract's CPU provisioning has to cover everything its actions
*cause*, since the whole tree is timed against the top-level payer. Its NET provisioning does not:
NET is fixed by what arrives on the wire — the input action's own bytes and its share of the
transaction overhead — and no inline action or notification adds to it, however deep the tree goes.

### Sizing

- **CPU and NET are replenishing rate limits, not balances.** A million calls and ten calls draw on
  the same weight. Exceeding it fails transactions until the averaging window rolls forward
  (`tx_cpu_usage_exceeded` / `tx_net_usage_exceeded`, naming the contract account); it does not run
  a balance down. Measure `cpu_usage_us` from a real trace on a test network — a figure from another
  chain or a debug build is not guidance.
- **RAM is occupancy, and it accumulates.** Under option (a) every row your contract creates is
  permanent state on *your* account. A contract expecting a million rows needs a policy sized for a
  million rows. This is where a port's costs actually live.
- **Failed transactions cost the payer nothing objectively** — `add_transaction_usage` is reached
  only on the success path. They are not free, but the cost does not land on your contract:
  a failure accrues *subjective* CPU against each top-level action's **first authorizer** (the
  transaction's, for an action carrying no authorization) on the node
  that ran it, and a stock node ships with `disable-subjective-payer-billing` **on**
  (`producer_plugin.cpp`), so `subjective_bill_failure` skips the payer entirely and bills only
  the authorizer. Under contract-pays those are different accounts — the payer is your contract,
  the first authorizer is the caller — so a caller's failures are throttled against the caller,
  which is the whole point of that default. Budget objective headroom for peaks; failures belong
  in the caller's retry logic, not your policy.

### What you do not need to change

Nothing about `require_auth`, `has_auth`, `require_recipient`, permission levels, or
`action_wrapper`. Authorization and payment are separate concerns on Wire, exactly as they were on
Antelope; what changed is only *who* the payment lands on by default.

---

## Step 4 — host functions added and removed

`cdt.imports`, at the toolchain root, lists every host function with its wasm type, and cdt-ld checks each linked
contract against it. A call to a function the chain does not have, or a declaration whose type differs from the
chain's, fails the link with an error naming the import — for example
`cdt-ld: error: <contract>.wasm imports env.kv_erase as (func (param i32 i32 i32) (result i64)), but the chain host function is (func (param i32 i32 i32) (result i32))`.

### Added on Wire

| Function(s) | Purpose |
|---|---|
| 19 × `kv_*` — `kv_set`, `kv_get`, `kv_erase`, `kv_it_*` (6), `kv_idx_*` (10) | The KV database that replaces `db_*_i64`. Full signatures in [kv-intrinsics-reference.md](kv-intrinsics-reference.md). |
| `get_ram_usage(account) → int64_t` | Bytes currently used by an account. `<sysio/system.h>`. |
| `get_permission_lower_bound(account, permission, buffer, size)` | Iterate an account's permissions from a starting point. `<sysio/permission.h>`. |
| `blake2b_256(data, data_len, hash, hash_len)` | BLAKE2b-256 hash. `<sysio/crypto_ext.h>`. (`blake2_f`, the compression-function primitive, is in both.) |
| `ed25519_verify(msg, msg_len, sig, 64, pub, 32)` | Ed25519 signature verification over the message bytes. `<sysio/crypto_ext.h>`; the C++ span wrapper is `ed25519_verify(message, signature, public_key)`. See [ed25519-verification.md](ed25519-verification.md). |
| `print_fmt(fmt, fmt_len, args, args_len)` | `std::format`-style console output in one call. Use it through `sysio::print_fmt` / `sysio::print`; see [Printing](#printing). |

### Removed on Wire

| Function(s) | What to do instead |
|---|---|
| `db_store_i64`, `db_update_i64`, `db_remove_i64`, `db_get_i64`, `db_next_i64`, `db_previous_i64`, `db_find_i64`, `db_lowerbound_i64`, `db_upperbound_i64`, `db_end_i64` | Use `multi_index` (see the [compatibility adjustments](#step-2--storage)) or the `kv_*` intrinsics. |
| `db_idx64_*`, `db_idx128_*`, `db_idx256_*`, `db_idx_double_*`, `db_idx_long_double_*` (50 in total) | `indexed_by` on `multi_index`, or `kv_idx_*`. |
| `send_deferred`, `cancel_deferred` | See [Features with no Wire equivalent](#features-with-no-wire-equivalent). |
| `get_permission_last_used`, `get_account_creation_time` | No equivalent intrinsic. Track it in contract state, or read it off-chain. |
| `add_security_group_participants`, `remove_security_group_participants`, `in_active_security_group`, `get_active_security_group` | No equivalent. Wire does not implement security groups. |
| `set_kv_parameters_packed` | No equivalent. Wire's KV parameters are not settable from a contract. |
| `send_context_free_inline`, `get_context_free_data` | See [Features with no Wire equivalent](#features-with-no-wire-equivalent). |
| `prints`, `prints_l`, `printi`, `printui`, `printi128`, `printui128`, `printsf`, `printdf`, `printqf`, `printn`, `printhex` | `sysio::print_fmt`, or `sysio::print`, which keeps its meaning; see [Printing](#printing). C `printf` and `puts` still work. |
| `sysio_assert(test, msg)` | `sysio::check(test, msg)`. The C API keeps `sysio_assert_message(msg, len)` and `sysio_assert_code(code)`, which take no condition and always abort. |
| `abort` | Nothing to do: CDT's libc provides `abort()`, which fails the action with `abort() called`. |
| `memcmp` | CDT's libc provides it. Only the sign of its result is defined: it returns the difference of the first bytes that differ, where the host function returned -1, 0 or 1. |
| `publication_time` | No equivalent: it was the current block's time. Use `current_time_point()`. |
| `transaction_size`, `expiration`, `tapos_block_num`, `tapos_block_prefix` | `read_transaction` returns the packed transaction; unpack its `sysio::transaction_header` for the expiration and TAPOS fields. |
| `set_proposed_producers_ex` | `set_proposed_producers`, which now takes the packed `producer_authority` schedule. Convert a legacy `producer_key` schedule with `sysio::to_producer_authorities`. |
| `get_blockchain_parameters_packed`, `set_blockchain_parameters_packed` | `get_parameters_packed` / `set_parameters_packed`, by parameter id. The `sysio::get_blockchain_parameters` / `set_blockchain_parameters` wrappers are unchanged apart from the struct. |

The security-group, `set_kv_parameters_packed` and context-free rows fail at compile time rather than at link time,
because CDT no longer declares them; so does every other removed function except `abort` and `memcmp`, which libc
still provides:

- `#include <sysio/security_group.h>` → `fatal error: 'sysio/security_group.h' file not found`; the
  header is gone entirely.
- `set_kv_parameters_packed` → `error: use of undeclared identifier`; `<sysio/privileged.h>` is
  still there, and every other setter in it still compiles.
- `send_context_free_inline` and `get_context_free_data` → `error: use of undeclared identifier`, and
  `action::send_context_free` → `error: no member named 'send_context_free'`.

### Changed on Wire

`check_permission_authorization` takes no delay, because Wire has no delayed transactions. Drop `delay_us` from a raw
call, and the `provided_delay` argument from a call to the C++ overload.

Every buffer is a pointer and a length, and a buffer whose size the function fixes must have exactly that size or the
action fails. A function whose output size varies copies as much of it as fits. `read_action_data`,
`read_transaction` and `get_active_producers` return the bytes copied, as on Antelope, and the full size for a
zero-size buffer; the others return the full size, so a zero-size call is the size query. Where Antelope left a short
buffer untouched (`get_action`, `get_code_hash`, `get_wasm_parameters_packed`), Wire writes the first bytes, and
`get_parameters_packed` no longer fails the action on a short buffer.

An output buffer may not overlap any other buffer of the same call: the action fails with `pointers not allowed to
alias`. Inputs may overlap each other. Address 0 is an ordinary address, valid for any buffer.

The C API headers carry the exact signatures; the changes from Antelope:

| Function(s) | Change |
|---|---|
| `sysio_assert_message`, `sysio_assert_code` | No condition argument: they always abort. `sysio::check` tests the condition first. |
| `set_proposed_producers` | Takes the packed `vector<producer_authority>` and returns nothing. The C++ wrapper takes `std::vector<producer_authority>` and returns `void`; the `producer_key` overload is gone (`sysio::to_producer_authorities` converts). |
| `get_action` | `get_action(index, buffer, size)`: no type argument, since there are no context-free actions. Returns -1 for an index out of range. The C++ wrapper is `sysio::get_action(index)`. |
| `sha1`, `sha256`, `sha512`, `ripemd160` and their `assert_` forms | Take the hash as a pointer and its length (20, 32, 64, 20). The C++ wrappers are unchanged. |
| `recover_key`, `assert_recover_key` | Take the digest as a pointer and its length (32). `recover_key` returns -1 for a malformed or unrecoverable signature. An Ethereum (EM) or Solana (ED) signature covers the text `WIRE message`, a line feed and the digest as 64 lowercase hex characters. |
| `is_feature_activated`, `preactivate_feature` | Take the digest as a pointer and its length (32). |
| `k1_recover` | Digest first: `k1_recover(digest, 32, sig, 65, pub, 65)`, in C and C++. |
| `blake2_f`, `blake2b_256`, `bls_fp_mod` | Return nothing; a wrong size fails the action. |
| `bls_g1_weighted_sum`, `bls_g2_weighted_sum`, `bls_pairing` | No count argument: the host derives it from the spans. An empty list fails the action, in C++ (`num == 0`) as in C. |
| `alt_bn128_add`, `alt_bn128_mul`, `alt_bn128_pair` | A wrong size fails the action, where Antelope returned -1. The results are unchanged: 0 on success, -1 for an invalid point, and 1 from `alt_bn128_pair` if the pairing check does not hold. |
| `mod_exp` | A result buffer whose size is not the modulus size fails the action, where Antelope returned -1. An empty modulus still returns -1. |
| `is_privileged`, `get_resource_limits`, `get_parameters_packed`, `get_wasm_parameters_packed` | Any contract may call them; they no longer need a privileged account. The setters still do. |
| `bls_pairing` | Also returns -1 for a point outside the r-order subgroup. |
| `sysio::blockchain_parameters` | Drops `max_transaction_delay`, as the chain's configuration does. |

### Unchanged

Everything else you already use is present with the same signature: `require_auth`, `require_auth2`,
`has_auth`, `require_recipient`, `is_account`, `send_inline`,
`read_action_data`, `action_data_size`, `current_receiver`, `get_sender`,
`get_code_hash`, `set_action_return_value`, `current_time`, `get_block_num`, `read_transaction`,
`get_active_producers`, `check_transaction_authorization`, the `privileged.h` functions that remain
(`set_resource_limits`, `set_parameters_packed`, `set_wasm_parameters_packed`, `set_privileged` — but not
`set_kv_parameters_packed`, removed above), `set_finalizers`, `sha3` and `keccak` with their `assert_` forms
(`assert_sha3`, `assert_keccak`, both in `<sysio/crypto_ext.hpp>`), and the BLS functions not listed above.

### Stricter arguments

Wire rejects argument values that Antelope accepted and ignored, so that a protocol feature can give those values a
meaning later. `check()` and the other wrappers already pass valid values. These matter for raw intrinsic calls:

| Argument | Wire accepts | Otherwise |
|---|---|---|
| `code` on `sysio_exit` | 0 only | the action fails |
| `keccak` on `sha3`, `final` on `blake2_f` | 0 or 1. CDT declares them `bool` | the action fails |
| `hash_len` on `sha3` | 32 only | the action fails |
| `struct_version` on `get_code_hash`, `max_version` on `get_wasm_parameters_packed` | 0 only | the action fails |
| error code on `sysio_assert_code` | a value below the reserved range (`generic_system_error`) | the action fails with a restricted-error-code failure instead of carrying the code |
| Packed arguments such as `send_inline` data | exactly the packed value, with no trailing bytes | the action fails, or `recover_key` returns -1 |
| Packed transaction for `check_transaction_authorization` | no transaction extensions and no context-free actions | the action fails |
| A buffer whose size the function fixes (digests, points, keys, signatures, `mod_exp`'s result) | exactly that size, which for `mod_exp`'s result is the modulus size | the action fails |

### Stricter action dispatch

The generated dispatcher, `SYSIO_DISPATCH` and the native-module dispatcher check the name and the data of a
contract's own actions, and `sysio::execute_action` in a hand-written `apply()` checks the data:

| Input | Wire accepts | Otherwise |
|---|---|---|
| Action data | exactly the declared arguments, with no bytes after them | the action fails with `action data has bytes left after the arguments` |
| Action name | a name the contract defines | the action fails with error code 1 |

A contract deployed on `sysio` needs no handler for the chain's own actions there: its native actions and
`onblock`. The chain checks the data of its native actions itself.

An action that declares `ignore<T>` parameters reads the rest of its data through `get_datastream()`, so the
dispatcher cannot check it. Read every byte the action accepts, then call
`sysio::check_action_data_consumed(get_datastream())`.

Notification handlers are not checked, including those a hand-written `apply()` routes through
`sysio::execute_action`. Their data belongs to another contract's action, and a handler may declare only the leading
arguments it uses.

An inline action to an action with no arguments carries no data. Send it with `std::tuple<>{}`: a
`std::vector<char>{}` packs its length, one byte, which the receiving action rejects.

### Printing

The chain has one console host function, `print_fmt`, which formats like `std::format`:

```cpp
sysio::print_fmt( "{} paid {} to {} ({:?})\n", from, quantity, to, memo );
sysio::print_fmt( "{:>12} {:#x} {:.3f}\n", "aligned", 255u, 3.14159 );
```

- The format string is checked against the arguments **at compile time**: a missing argument, a malformed field, or
  a spec that does not fit its argument (`{:d}` on a string) fails to compile. `{{` and `}}` print a brace.
- The arguments are integers up to 128 bits, `float`, `double`, `long double`, `bool`, `char`, strings
  (`std::string`, `std::string_view`, `const char*`, `char` arrays), `sysio::name`, bytes (`checksum256` and the
  other `fixed_bytes`, a `std::span` of bytes — printed as lowercase hex), and `asset`, `extended_asset`, `symbol`,
  `symbol_code` and `extended_symbol`, which print as their strings. Cast an enum to its underlying type.
- The contract only packs the arguments; the node formats them, and only when its console output is on. A bad
  format passed through `sysio::runtime_format` prints an error marker instead of failing the action.
- `sysio::print( a, b, c )` still concatenates its arguments, in one `print_fmt` call when they are all
  `print_fmt` arguments. A type with a `print()` member still prints through it,
  and in a `print` with several arguments so does one with a `print(const T&)` function in its namespace.
- `print`, `printl` and `printhex` of one long text or bytes value print all of it. One `print_fmt` call prints at
  most 4 KiB and ends cut output with an error marker; `{:c}` takes an integer from 0 to 255. The limits are in
  `<sysio/print.h>`.
- `print_f` is gone: rewrite `print_f( "x = %\n", x )` as `print_fmt( "x = {}\n", x )`.

---

## Features with no Wire equivalent

**Deferred transactions.** `send_deferred` and `cancel_deferred` do not exist — neither in CDT nor
in the chain. Antelope deprecated them; Wire does not implement them. Replacements, in order of
preference:

- **Inline actions** for work that must happen as part of the same transaction.
- **An off-chain scheduler** — a service that watches state and pushes the follow-up transaction.
  With contract-pays billing this is cheaper to operate than it was on Antelope: the relayer needs no
  per-user staking, only an account whose signatures the contract will accept.
- **A queue table plus a `crank`-style action** that any caller can invoke to advance pending work.

**`get_permission_last_used` / `get_account_creation_time`.** Not available as intrinsics. Record
what you need in your own tables, or query the history API off-chain.

**Context-free actions and context-free data.** The chain rejects a transaction that carries
context-free actions, and with them any context-free data, and a contract cannot send a context-free
inline action. Wire bills every byte of a transaction as NET and never prunes context-free data, so a
context-free action has nothing to offer over a regular one. Send a regular action, or a regular
inline action, and carry the data as its arguments. `sysio::transaction` keeps its
`context_free_actions` field, which must stay empty, so a transaction still packs as the chain
expects.

---

## Worth adopting once the port works

None of this is required to ship. Do it after the contract builds, deploys and passes its tests.

- **[`kv::scoped_table`](kv-scoped-table.md)** — the lowest-friction upgrade from `multi_index`:
  identical scope semantics and byte-identical primary keys, without the object-cache overhead.
- **[`kv::table`](kv-table.md) and [`kv::global`](kv-global.md)** — user-defined key structs and
  single-value config, with direct-copy serialization for ABI-identical values.
- **Long table names** via the `_i` literal — `a-zA-Z0-9_.`, with no length limit.
- **[Protocol Buffers](protocol-buffers.md)** — protobuf-encoded action data via `sysio::pb<T>`, with
  the `FileDescriptorSet` embedded in the ABI so clients can decode it. Useful when you need schema
  evolution or a language-neutral wire format.
- **[Native testing](native-tester-compilation.md)** — compile the contract to a host executable
  with mockable intrinsics, and debug it under `gdb`/`lldb`.

---

## Porting checklist

1. Build Wire CDT from `master` ([BUILD.md](../BUILD.md)) — the published `v1.0.0` is missing
   fixes this guide assumes. Add CMake and a build tool, and confirm `cdt-cpp --version` resolves
   to the binary you meant. When a release lands, install the **base and `-dev` packages both**.
2. Rename `eosio` → `sysio` across sources and headers, including the `eosio_assert` /
   `eosio_exit` C API that a `\beosio\b` pass skips. Review the diff for string literals. **CMake
   is not a substitution**: `find_package(eosio.cdt)` becomes `find_package(cdt)` and
   `${EOSIO_CDT_ROOT}` becomes `${CDT_ROOT}` — `sysio.cdt` does not exist.
3. Build. Every remaining `eosio` reference is now a compiler error with a file and line.
4. Sweep `it++` → `++it` and `it--` → `--it` on table iterators; the postfix forms are deleted.
   Drop any explicit template argument on `find` / `require_find` / `get` / `lower_bound` /
   `upper_bound` — Wire gives each concrete `name` and `uint64_t` overloads where upstream has a
   member template. Read every reverse loop that erases or emplaces, and every secondary iterator
   stepped after a `modify` of its key: both compile unchanged and behave differently.
5. Search for direct `db_*_i64` / `db_idx*` calls — those must be rewritten. `multi_index` table
   declarations carry over; what needs touching is step 4, and the default-constructibility shape
   above if your row is nested in the contract, carries member initializers, *and* the table is
   held as a data member.
6. Secondary-index keys must be `uint64_t`, `uint128_t`, `double`, `long double` or
   `checksum256` — the five upstream allows, so a port already satisfies it. Give a `std::string`
   or `std::vector` key a fixed-width surrogate; for a wider key in new code, use `kv::table`.
7. **Find every storage mutator that names a user as payer** — `emplace` and `modify` on a table,
   and `singleton::set(value, user)` / `get_or_create(user, ...)`, which forward that payer
   straight into `kv_multi_index::emplace` / `modify` and so hit the same rejection. Decide, per
   table, whether the contract absorbs the RAM (`get_self()`) or the client supplies
   `sysio.payer`.
8. Replace any `send_deferred` with an inline action, an off-chain relayer, or a crank action.
   Rewrite `print_f` calls as `print_fmt` with `{}` fields, `eosio_assert`-style calls as `sysio::check`, and the
   raw host calls whose signatures changed ([Step 4](#changed-on-wire)).
9. Regenerate the ABI and diff it with `cdt-abidiff`, which compares every section including the
   table metadata this port changes.
10. Test natively — see [native-tester-compilation.md](native-tester-compilation.md).
11. Deploy to a test network. Get a policy on the **contract account** before the first call, sized
    from the ×10 `setcode` charge, the ABI at 1×, the one-time 152-byte account-metadata row, and
    the rows the contract will hold.
12. Update front-end `get_table_rows` calls for the `{key, value}` response shape.
13. Measure `cpu_usage_us` and the action's billable NET size from a real trace, and size the
    production policy from those numbers.

---

## Further reading

**In this repository**

| Doc | Topic |
|---|---|
| [KV Storage Guide](kv-storage-guide.md) | The storage layer, the decision matrix, and `multi_index` → `kv::table` migration |
| [abi-tables.md](abi-tables.md) | What abigen describes and what it refuses — row types, table names, `[[sysio::kv_key]]` |
| [kv-intrinsics-reference.md](kv-intrinsics-reference.md) | All 19 KV host functions |
| [kv-abi-key-metadata.md](kv-abi-key-metadata.md) | How key metadata lands in the ABI |
| [native-tester-compilation.md](native-tester-compilation.md) | Host-side contract testing |
| [protocol-buffers.md](protocol-buffers.md) | Protobuf action data |
| [BUILD.md](../BUILD.md) | Building, installing and packaging the toolchain |

**In [wire-sysio](https://github.com/Wire-Network/wire-sysio)**

| Doc | Topic |
|---|---|
| [`docs/roa-overview.md`](https://github.com/Wire-Network/wire-sysio/blob/master/docs/roa-overview.md) | The resource model in full — policies, tiers, throughput, spam control, scenarios |
| [docs/kv-ram-billing.md](https://github.com/Wire-Network/wire-sysio/blob/master/docs/kv-ram-billing.md) | KV vs legacy RAM billing, with the per-row constants |
| [docs/get-table-rows-api.md](https://github.com/Wire-Network/wire-sysio/blob/master/docs/get-table-rows-api.md) | Querying tables, and what changed from the old endpoint |
| [docs/key-formats.md](https://github.com/Wire-Network/wire-sysio/blob/master/docs/key-formats.md) | Supported public-key formats |
| [docs/contract-upgrade-order.md](https://github.com/Wire-Network/wire-sysio/blob/master/docs/contract-upgrade-order.md) | Deploying a coupled set of contracts safely |
