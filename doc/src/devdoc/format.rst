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

For a simple XYZ reader, read the atom count using
``parse<size_t>(file_.readline())``, read the comment line, then use
``scan(line, name, x, y, z)`` to read each atom. ``parse<T>`` converts a
whole input to one value, while ``scan`` fills the supplied variables and
returns the number of characters consumed. A writer emits the atom count and
comment, then one line per atom with its name and coordinates. For random
access, ``forward()`` saves the current offset from ``file_.tellpos()``,
skips those same lines without building a frame, and returns the saved
offset. Return ``nullopt`` if there is no next frame.

Declare the class in ``include/chemfiles/formats`` and put its implementation
in ``src/formats``. Specialize ``format_metadata<YourFormat>()`` with the
format name, optional extension, and supported operations. Include the new
header and add ``this->add_format<YourFormat>();`` in the
``FormatFactory`` constructor in ``src/FormatFactory.cpp``.

For example, this smoke test uses the registered XYZ format and exercises
writing, scanning, and reading through ``Trajectory``.

.. code-block:: cpp

   #include <cassert>
   #include <chemfiles.hpp>

   int main() {
       chemfiles::Frame frame;
       frame.add_atom(chemfiles::Atom("He"), {0.0, 1.0, 2.0});
       {
           chemfiles::Trajectory output("example.xyz", 'w');
           output.write(frame);
       }
       chemfiles::Trajectory input("example.xyz");
       assert(input.size() == 1);
       auto first = input.read_at(0);
       assert(first[0].name() == "He");
       assert(first.positions()[0][1] == 1.0);
   }

Add format tests under ``tests/formats``. Add shared fixture files to
`chemfiles/tests-data <https://github.com/chemfiles/tests-data>`__, then update
``TESTS_DATA_GIT`` and the archive hash in ``tests/CMakeLists.txt`` to match the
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
