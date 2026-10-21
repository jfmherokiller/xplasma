# SPDX-License-Identifier: GPL-3.0-or-later
# Qt 5's moc for the *host*, from a pinned qtbase source tree, without Qt 5's
# own configure (which wants make and, outside release tarballs, Perl).
# Mirrors src/tools/bootstrap/bootstrap.pro and src/tools/moc/moc.pro: the
# bootstrap build reads qconfig-bootstrapped.h, and release tarballs carry
# the forwarding headers, so nothing configure generates is needed.
#
#   cmake -S cmake/qt5-moc -B BUILD -G Ninja -DQT5_SOURCE_DIR=.../qtbase-everywhere-src-5.15.2
cmake_minimum_required(VERSION 3.24)
project(xplasma-qt5-moc LANGUAGES C CXX)

if(NOT IS_DIRECTORY "${QT5_SOURCE_DIR}/src/tools/moc")
  message(FATAL_ERROR "Set QT5_SOURCE_DIR to an unpacked qtbase 5.15 source tree")
endif()
file(STRINGS "${QT5_SOURCE_DIR}/.qmake.conf" _version REGEX "^MODULE_VERSION *=")
string(REGEX MATCH "5\\.15\\.[0-9]+" QT5_VERSION "${_version}")
if(NOT QT5_VERSION)
  message(FATAL_ERROR "${QT5_SOURCE_DIR} is not qtbase 5.15")
endif()
string(REPLACE "." ";" _parts "${QT5_VERSION}")
list(GET _parts 2 QT5_PATCH)

set(CMAKE_CXX_STANDARD 11)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(src "${QT5_SOURCE_DIR}/src")
if(CMAKE_HOST_SYSTEM_NAME STREQUAL "FreeBSD")
  set(mkspec freebsd-clang)
elseif(CMAKE_HOST_SYSTEM_NAME STREQUAL "Linux")
  set(mkspec linux-clang)
else()
  message(FATAL_ERROR "No Qt 5 mkspec chosen for ${CMAKE_HOST_SYSTEM_NAME}")
endif()

set(bootstrap_sources
  corelib/codecs/qlatincodec.cpp corelib/codecs/qtextcodec.cpp corelib/codecs/qutfcodec.cpp
  corelib/global/qendian.cpp corelib/global/qglobal.cpp corelib/global/qlogging.cpp
  corelib/global/qmalloc.cpp corelib/global/qnumeric.cpp
  corelib/global/qoperatingsystemversion.cpp corelib/global/qrandom.cpp
  corelib/io/qabstractfileengine.cpp corelib/io/qbuffer.cpp corelib/io/qdebug.cpp
  corelib/io/qdir.cpp corelib/io/qdiriterator.cpp corelib/io/qfile.cpp corelib/io/qfileinfo.cpp
  corelib/io/qfilesystementry.cpp corelib/io/qfilesystemengine.cpp corelib/io/qfsfileengine.cpp
  corelib/io/qfsfileengine_iterator.cpp corelib/io/qiodevice.cpp corelib/io/qipaddress.cpp
  corelib/io/qfiledevice.cpp corelib/io/qresource.cpp corelib/io/qtemporarydir.cpp
  corelib/io/qtemporaryfile.cpp corelib/io/qsavefile.cpp corelib/io/qstandardpaths.cpp
  corelib/io/qloggingcategory.cpp corelib/io/qloggingregistry.cpp corelib/io/qurl.cpp
  corelib/io/qurlidna.cpp corelib/io/qurlquery.cpp corelib/io/qurlrecode.cpp
  corelib/kernel/qcoreapplication.cpp corelib/kernel/qcoreglobaldata.cpp
  corelib/kernel/qmetatype.cpp corelib/kernel/qvariant.cpp corelib/kernel/qsystemerror.cpp
  corelib/kernel/qsharedmemory.cpp corelib/kernel/qsystemsemaphore.cpp
  corelib/plugin/quuid.cpp
  corelib/serialization/qcborcommon.cpp corelib/serialization/qcborstreamwriter.cpp
  corelib/serialization/qcborvalue.cpp corelib/serialization/qdatastream.cpp
  corelib/serialization/qjsoncbor.cpp corelib/serialization/qjsondocument.cpp
  corelib/serialization/qjsonobject.cpp corelib/serialization/qjsonarray.cpp
  corelib/serialization/qjsonvalue.cpp corelib/serialization/qjsonparser.cpp
  corelib/serialization/qjsonwriter.cpp corelib/serialization/qtextstream.cpp
  corelib/serialization/qxmlutils.cpp corelib/serialization/qxmlstream.cpp
  corelib/text/qbytearray.cpp corelib/text/qbytearraylist.cpp corelib/text/qbytearraymatcher.cpp
  corelib/text/qlocale.cpp corelib/text/qlocale_tools.cpp corelib/text/qregexp.cpp
  corelib/text/qstring.cpp corelib/text/qstringbuilder.cpp corelib/text/qstring_compat.cpp
  corelib/text/qstringlist.cpp corelib/text/qstringview.cpp corelib/text/qvsnprintf.cpp
  corelib/time/qcalendar.cpp corelib/time/qdatetime.cpp corelib/time/qgregoriancalendar.cpp
  corelib/time/qromancalendar.cpp
  corelib/tools/qarraydata.cpp corelib/tools/qbitarray.cpp corelib/tools/qcommandlineparser.cpp
  corelib/tools/qcommandlineoption.cpp corelib/tools/qcryptographichash.cpp corelib/tools/qhash.cpp
  corelib/tools/qlist.cpp corelib/tools/qmap.cpp corelib/tools/qringbuffer.cpp
  corelib/tools/qpoint.cpp corelib/tools/qrect.cpp corelib/tools/qsize.cpp corelib/tools/qline.cpp
  corelib/tools/qversionnumber.cpp
  xml/dom/qdom.cpp xml/sax/qxml.cpp
  # unix
  corelib/kernel/qcore_unix.cpp corelib/kernel/qsharedmemory_posix.cpp
  corelib/kernel/qsharedmemory_systemv.cpp corelib/kernel/qsharedmemory_unix.cpp
  corelib/kernel/qsystemsemaphore_posix.cpp corelib/kernel/qsystemsemaphore_systemv.cpp
  corelib/kernel/qsystemsemaphore_unix.cpp corelib/io/qfilesystemengine_unix.cpp
  corelib/io/qfilesystemiterator_unix.cpp corelib/io/qfsfileengine_unix.cpp
  corelib/io/qstandardpaths_unix.cpp
  # zlib (bundled: the host's is not assumed)
  3rdparty/zlib/src/adler32.c 3rdparty/zlib/src/compress.c 3rdparty/zlib/src/crc32.c
  3rdparty/zlib/src/deflate.c 3rdparty/zlib/src/gzclose.c 3rdparty/zlib/src/gzlib.c
  3rdparty/zlib/src/gzread.c 3rdparty/zlib/src/gzwrite.c 3rdparty/zlib/src/infback.c
  3rdparty/zlib/src/inffast.c 3rdparty/zlib/src/inflate.c 3rdparty/zlib/src/inftrees.c
  3rdparty/zlib/src/trees.c 3rdparty/zlib/src/uncompr.c 3rdparty/zlib/src/zutil.c)
list(TRANSFORM bootstrap_sources PREPEND "${src}/")

add_library(QtBootstrap STATIC ${bootstrap_sources})
set(inc "${QT5_SOURCE_DIR}/include")
target_include_directories(QtBootstrap PUBLIC
  "${QT5_SOURCE_DIR}/mkspecs/${mkspec}"
  "${inc}" "${inc}/QtCore" "${inc}/QtCore/${QT5_VERSION}" "${inc}/QtCore/${QT5_VERSION}/QtCore"
  "${inc}/QtXml" "${inc}/QtXml/${QT5_VERSION}" "${inc}/QtXml/${QT5_VERSION}/QtXml"
  "${src}/tools" "${src}/3rdparty/tinycbor/src" "${src}/3rdparty/zlib/src")
target_compile_definitions(QtBootstrap PUBLIC
  QT_VERSION_STR="${QT5_VERSION}" QT_VERSION_MAJOR=5 QT_VERSION_MINOR=15 QT_VERSION_PATCH=${QT5_PATCH}
  QT_BOOTSTRAPPED QT_STATIC QT_NO_CAST_TO_ASCII QT_NO_FOREACH QT_NO_CAST_FROM_ASCII
  # (what Qt's own qt_module/qt_tool/qt_build_config features add; the
  # module is Bootstrap -- QT_BUILD_CORE_LIB would pull in Core-only code)
  QT_BUILD_BOOTSTRAP_LIB QT_BUILDING_QT QT_USE_QSTRINGBUILDER QT_NO_JAVA_STYLE_ITERATORS QT_NO_LINKED_LIST)
# 5.15.2 uses std::numeric_limits without <limits> (fixed in 5.15.3); libc++
# happens to pull it in, newer libstdc++ doesn't.
target_compile_options(QtBootstrap PUBLIC "$<$<COMPILE_LANGUAGE:CXX>:-includelimits>")

add_executable(moc
  "${src}/tools/moc/main.cpp" "${src}/tools/moc/moc.cpp" "${src}/tools/moc/preprocessor.cpp"
  "${src}/tools/moc/generator.cpp" "${src}/tools/moc/parser.cpp" "${src}/tools/moc/token.cpp"
  "${src}/tools/moc/collectjson.cpp")
target_include_directories(moc PRIVATE "${src}/tools/moc")
target_compile_definitions(moc PRIVATE QT_MOC QT_NO_CAST_FROM_BYTEARRAY QT_NO_COMPRESS)
target_link_libraries(moc PRIVATE QtBootstrap)
