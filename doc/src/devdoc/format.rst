.. _class-Format:

``Format`` classes
==================

Interface for formats
---------------------

.. doxygenclass:: chemfiles::Format
    :members:

.. doxygenclass:: chemfiles::TextFormat
    :members:

Adding a format
---------------

Use ``TextFormat`` for line-oriented formats such as XYZ. It provides the
``TextFile`` that handles streams, seeking, and compression. Implement
``read_next`` and ``write_next`` for the operations the format supports.
Implement ``Format`` directly if the file is binary or the format needs
different I/O, such as a format-specific library. Add a ``File``
implementation only if existing file classes cannot provide that I/O.

Every ``TextFormat`` subclass must implement ``forward()``. Opening a file
for reading or appending scans its frame positions using this method.
``forward()`` saves the start offset, skips a complete frame, and returns
the offset. Return ``nullopt`` at the end of the file.

This basic XYZ variant stores only atom names and Cartesian coordinates.
It uses the constructors inherited from ``TextFormat`` for files and memory.

.. code-block:: cpp

   #include <chemfiles.hpp>
   #include "chemfiles/Format.hpp"
   #include "chemfiles/FormatMetadata.hpp"
   #include "chemfiles/parse.hpp"

   namespace chemfiles {

   class BasicXYZ final: public TextFormat {
   public:
       using TextFormat::TextFormat;

       void read_next(Frame& frame) override {
           const auto count = parse<size_t>(required_line());
           required_line(); // Comment line
           for (size_t i = 0; i < count; i++) {
               std::string name;
               double x = 0, y = 0, z = 0;
               scan(required_line(), name, x, y, z);
               frame.add_atom(Atom(name), {x, y, z});
           }
       }

       void write_next(const Frame& frame) override {
           file_.print("{}\n\n", frame.size());
           for (size_t i = 0; i < frame.size(); i++) {
               const auto& position = frame.positions()[i];
               file_.print("{} {:g} {:g} {:g}\n", frame[i].name(),
                           position[0], position[1], position[2]);
           }
       }

       optional<uint64_t> forward() override {
           const auto offset = file_.tellpos();
           const auto header = file_.readline();
           if (header.empty() && file_.eof()) {
               return nullopt;
           }
           const auto count = parse<size_t>(header);
           required_line(); // Comment line
           for (size_t i = 0; i < count; i++) {
               required_line();
           }
           return offset;
       }

   private:
       std::string_view required_line() {
           const auto line = file_.readline();
           if (line.empty() && file_.eof()) {
               throw FormatError("incomplete Basic XYZ frame");
           }
           return line;
       }
   };

   template<> const FormatMetadata& format_metadata<BasicXYZ>() {
       static FormatMetadata metadata;
       metadata.name = "Basic XYZ";
       metadata.extension = ".bxyz";
       metadata.description = "Basic XYZ coordinates";
       metadata.read = true;
       metadata.write = true;
       metadata.memory = true;
       metadata.atoms = true;
       metadata.positions = true;
       return metadata;
   }

   } // namespace chemfiles

Declare the class and its metadata specialization in ``include/chemfiles/formats``
and put its implementation in ``src/formats``. Include the new header and
add ``this->add_format<BasicXYZ>();`` in the ``FormatFactory`` constructor in
``src/FormatFactory.cpp``. The extension must start with a dot, and any
reference URL must use HTTP or HTTPS. Provide a memory-buffer constructor
when the format supports memory I/O. Add a ``doxygenclass`` entry under
Implemented formats below.

Add format tests under ``tests/formats``. Add shared fixture files to
`chemfiles/tests-data <https://github.com/chemfiles/tests-data>`__, then update
``TESTS_DATA_GIT`` and the SHA-1 in ``EXPECTED_HASH`` in
``tests/CMakeLists.txt`` to match the
commit containing those fixtures. Test sequential reads, random access, and
round trips for formats that support writing.

Implemented formats
-------------------

These classes implement the format interface defined previously.

.. binary/non text based formats

.. doxygenclass:: chemfiles::AmberTrajectory

.. doxygenclass:: chemfiles::AmberRestart

.. doxygenclass:: chemfiles::TNGFormat

.. doxygenclass:: chemfiles::TinkerFormat

.. doxygenclass:: chemfiles::Molfile

.. doxygenenum:: chemfiles::MolfileFormat

.. doxygenclass:: chemfiles::CIFFormat

.. doxygenclass:: chemfiles::CMLFormat

.. doxygenclass:: chemfiles::mmCIFFormat

.. doxygenclass:: chemfiles::MMTFFormat

.. doxygenclass:: chemfiles::TRRFormat

.. doxygenclass:: chemfiles::XTCFormat

.. text based formats

.. doxygenclass:: chemfiles::XYZFormat

.. doxygenclass:: chemfiles::CSSRFormat

.. doxygenclass:: chemfiles::GROFormat

.. doxygenclass:: chemfiles::LAMMPSDataFormat

.. doxygenclass:: chemfiles::MOL2Format

.. doxygenclass:: chemfiles::PDBFormat

.. doxygenclass:: chemfiles::SDFFormat

.. doxygenclass:: chemfiles::SMIFormat
