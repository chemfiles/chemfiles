Supported formats
=================

List of supported formats
-------------------------

This page list the supported formats in chemfiles, with a link to the format
specification. For each format, it is also indicated which kind of data can be
read or written with |yes| for 'yes' and |no| for 'no'. Even if chemfiles can
read some type of data from a file, this does not mean that all files of this
format will contain this type of data.

The *Extension* column gives the extension used when trying to detect the
format. If your file does not have this extension, you can also use the string
in the *Format* column as a parameter to the :cpp:class:`chemfiles::Trajectory`
constructor to manually specify which format to use.

.. role:: red

.. |yes| replace:: `✓`
.. |no| replace:: :red:`✗`

.. csv-table::
   :file: formats-overview.csv
   :header-rows: 1
   :class: formats-table
   :widths: 20, 11, 6, 6, 6, 7, 7, 7, 9, 9, 9


- **LAMMPS** format corresponds to trajectory files written by the LAMMPS `dump
  <https://lammps.sandia.gov/doc/dump.html>`_ command. Files written with
  ``dump_modify triclinic/general`` are read with the restricted cell of the
  general box. The box corner is the origin O: a general position P is read as
  O + R (P - O) in the restricted frame, where R is the rotation of the restricted
  frame (the restricted origin is O), and a general velocity v as R v. Other
  per-atom vectors keep their file orientation. The positions come from the first
  complete representation of ``xu yu zu``, ``xsu ysu zsu``, ``x y z`` and ``xs ys zs``
  (in that order), where a representation is complete when its three distinct axes
  are all in the file; if none is complete, the read is an error. Velocities
  (``vx vy vz``) are rotated when all three are in the file; a partial velocity
  triplet is an error. The original edge vectors and origin are in the
  ``lammps_general_*`` frame properties. Writing uses the restricted cell only and
  drops these properties.

  A box that is nearly orthogonal can be rejected by the cell: for example
  ``A = (1, 0, 0)``, ``B = (1.5e-5, 1, 0)``, ``C = (0, 0, 1)`` fails on both the
  general and the restricted header, with the cell's orthorhombic check. This is a
  limit of the cell, not of the general box.
- **LAMMPS Data** format corresponds to LAMMPS data files, as read by the LAMMPS
  `read_data <https://lammps.sandia.gov/doc/read_data.html>`_ command.

.. note:: in-memory IO

    Additionally, some formats support reading and writing directly to memory,
    without going through a file. At this time, all text based files (excluding
    those backed by the Molfiles plugin) support both reading and writing directly
    to memory. The MMTF format supports reading from a memory buffer, but does not
    support writing. It is also possible to read a compressed GZ or XZ file directly
    to memory buffer, but writing compressed files is not supported.

Asking for a new format
-----------------------

If you want to use chemfiles with a format which is not yet implemented, you may
easily add it by yourself if you know some C++. See the ``src/formats/XYZ.cpp``
file for example. The list of planned formats can be found `here
<gh-new-format_>`_. If you can not find your favorite format in this list, you
can `open an issue <gh-new-issue_>`_ with a description of the format, or even
better a link to the format specification.

.. _gh-new-format: https://github.com/chemfiles/chemfiles/labels/A-formats
.. _gh-new-issue: https://github.com/chemfiles/chemfiles/issues/new
