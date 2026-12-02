// Expected: cannot serialize \[std::unique_ptr<Command>\]: the sealed \[Command\]
// Expected: has no virtual function, a pointer to it cannot tell the type of its object\. Give it a virtual destructor

#include <vide/archive/binary.hpp>
#include <vide/sealed.hpp>
#include <vide/type/sealed.hpp>

#include <memory>


struct Move;

struct [[=vide::sealed{^^Move}]] Command {
	template <class Archive> void serialize(Archive&) {}
};

struct Move : Command {};

void save_it(vide::BinaryOutputArchive& ar, const std::unique_ptr<Command>& command) {
	ar(command);
}
