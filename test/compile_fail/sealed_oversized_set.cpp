// Expected: the sealed \[Command\]
// Expected: 256 positions, at most 255 fit vide::sealed_id_t \(VIDE_SEALED_ID_TYPE\)

#include <vide/archive/binary.hpp>
#include <vide/type/sealed.hpp>

#include <memory>


struct Move;

// Placeholders, as removed types leave them
#define VOID_4 ^^void, ^^void, ^^void, ^^void
#define VOID_16 VOID_4, VOID_4, VOID_4, VOID_4
#define VOID_64 VOID_16, VOID_16, VOID_16, VOID_16
#define VOID_255 VOID_64, VOID_64, VOID_64, VOID_16, VOID_16, VOID_16, VOID_4, VOID_4, VOID_4, ^^void, ^^void, ^^void

struct [[=vide::sealed{VOID_255, ^^Move}]] Command {
	virtual ~Command() = default;
	template <class Archive> void serialize(Archive&) {}
};

struct Move : Command {
	template <class Archive> void serialize(Archive&) {}
};

void save_it(vide::BinaryOutputArchive& ar, const std::unique_ptr<Command>& command) {
	ar(command);
}
