//# tTableSync.cc : this program tests the PlainTable sync functionality
//# Copyright (C) 2013
//# Associated Universities, Inc. Washington DC, USA.
//#
//# This program is free software; you can redistribute it and/or modify it
//# under the terms of the GNU General Public License as published by the Free
//# Software Foundation; either version 2 of the License, or (at your option)
//# any later version.
//#
//# This program is distributed in the hope that it will be useful, but WITHOUT
//# ANY WARRANTY; without even the implied warranty of MERCHANTABILITY or
//# FITNESS FOR A PARTICULAR PURPOSE.  See the GNU General Public License for
//# more details.
//#
//# You should have received a copy of the GNU General Public License along
//# with this program; if not, write to the Free Software Foundation, Inc.,
//# 675 Massachusetts Ave, Cambridge, MA 02139, USA.
//#
//# Correspondence concerning AIPS++ should be addressed as follows:
//#        Internet email: aips2-request@nrao.edu.
//#        Postal address: AIPS++ Project Office
//#                        National Radio Astronomy Observatory
//#                        520 Edgemont Road
//#                        Charlottesville, VA 22903-2475 USA
//#

#include <casacore/tables/DataMan/StManAipsIO.h>
#include <casacore/tables/Tables/PlainTable.h>
#include <casacore/tables/Tables/ScaColDesc.h>
#include <casacore/tables/Tables/SetupNewTab.h>
#include <casacore/tables/Tables/TableDesc.h>
#include <casacore/tables/Tables/TableLock.h>
#include <casacore/casa/Utilities/Assert.h>

#include <casacore/casa/namespace.h>

#include <chrono>
#include <thread>
// <summary>
// Test program to exercise PlainTable::syncTable()
// </summary>

// This program... is very WIP, trying to trigger PlaintTable::tableSync - re #1119,
// PR #1199 / CAS-13926 tests...

// create a PlaintTable with given name and number of rows, one column 'x'
void createTable(String tname, rownr_t nrows)
{
    TableDesc tdesc(tname, "1", TableDesc::New);
    tdesc.addColumn (ScalarColumnDesc<Int> ("x","Comment for column x"));
    StManAipsIO stm;
    SetupNewTable setup(tname, tdesc, Table::New);
    setup.bindColumn ("x", stm);

    TableLock lock(TableLock::UserNoReadLocking);
    // TableLock lock(TableLock::AutoLocking);

    PlainTable tab(setup, nrows, true, lock, Table::AipsrcEndian, TSMOption());
    if ( !tab.isNull()) {
        auto res = tab.lock(FileLocker::Write, 1);
        tab.unlock();
    }
}

int main()
{
    auto tname = "tTabSync_table.ms";
    rownr_t nrows = 10;

    try {
        createTable(tname, nrows);
        // auto res = tab.lock(true);
    } catch (std::exception& x) {
        std::cout << "Caught an exception while creating table: " << x.what() << std::endl;
	return 1;
    }

    try {
        const size_t maxthreads = 2;

#ifdef _OPENMP
#pragma omp parallel for num_threads(maxthreads)
#endif
        // const size_t maxthreads = 1;
        for(size_t tid = 0; tid < maxthreads; ++tid) {
            if (tid > 0) {
                std::this_thread::sleep_for(std::chrono::milliseconds(50));
            }
#ifdef _OPENMP
            std::cerr << "I'm thread " << omp_get_thread_num() << std::endl;
#endif
            // PlainTable
            Table tab2(tname, Table::Update);
            auto res2 = tab2.lock(FileLocker::Write, 1);
            AlwaysAssertExit(res2);

            // A) try to modify table by changing descr/columns
            tab2.addColumn(ScalarColumnDesc<Int> ("y" +
                                                  std::to_string((tid+1) * 2 * ::getpid()),
                                                  "Comment for y_i - addition", false));
            AlwaysAssertExit(tab2.hasLock());
            // tab2.flush(true);

            // B) try to modify table by changing number of rows
            AlwaysAssertExit(tab2.canAddRow());
            tab2.addRow(1, true);
            // PlainTable::tableCache().remove(tname);
            tab2.flush(true);

            tab2.resync();

            // C) try to modify table by changing its keywords
            Record keywords;
            keywords.define("kw_1", 22);
            keywords.define("kw_other", "bla");
            tab2.rwKeywordSet().assign(keywords);
            // tab2.flush(true);

            // D) try to modify table by editing values of a column
            ScalarColumn<Int> col(tab2, "x");
            for (rownr_t row = 0; row < nrows; ++row ) {
                col.put(row, 33);
            }
            // tab2.flush();
            tab2.unlock();
            std::this_thread::sleep_for(std::chrono::milliseconds(200));
        }

    } catch (std::exception& x) {
        std::cout << "Caught an exception: " << x.what() << std::endl;
	return 1;
    }
    return 0;   // exit with success status
}
