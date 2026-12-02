// Expected: cannot serialize \[std::unique_ptr<Command>\]: the sealed \[Command\]
// Expected: lists vide::sealed\{\^\^Move\}, which has invalid positions:
// Expected: 1: \[Move\] is sealed again, a hierarchy has one \[\[=vide::sealed\{\.\.\.\}\]\]

#include <vide/archive/binary.hpp>
#include <vide/sealed.hpp>
#include <vide/type/sealed.hpp>

#include <memory>


struct Move;
struct Walk;

struct [[=vide::sealed{^^Move}]] Command {
	virtual ~Command() = default;
	template <class Archive> void serialize(Archive&) {}
};

struct [[=vide::sealed{^^Walk}]] Move : Command {};

struct Walk : Move {};

void save_it(vide::BinaryOutputArchive& ar, const std::unique_ptr<Command>& command) {
	ar(command);
}
