////////////////////////////////////////////////////////////////////////////////
//                                                                            //
//    OpenParEMg - A GUI for OpenParEM3D                                      //
//    Copyright (C) 2026 Brian Young                                          //
//                                                                            //
//    This program is free software: you can redistribute it and/or modify    //
//    it under the terms of the GNU General Public License as published by    //
//    the Free Software Foundation, either version 3 of the License, or       //
//    (at your option) any later version.                                     //
//                                                                            //
//    This program is distributed in the hope that it will be useful,         //
//    but WITHOUT ANY WARRANTY; without even the implied warranty of          //
//    MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the           //
//    GNU General Public License for more details.                            //
//                                                                            //
//    You should have received a copy of the GNU General Public License       //
//    along with this program.  If not, see <http://www.gnu.org/licenses/>.   //
//                                                                            //
////////////////////////////////////////////////////////////////////////////////


#ifndef SPORTNUMBERS_H
#define SPORTNUMBERS_H

#include <vector>
#include <cstddef>

class SportNumbers
{
public:
    SportNumbers();
    void add (size_t);
    void remove (size_t);
    bool isAssigned (size_t);
    bool isStartWith1 ();
    bool isContiguous ();
    bool hasDuplicates ();
    void clear ();
    size_t next ();
    void print ();

private:
    std::vector<int> sportList;
};

#endif // SPORTNUMBERS_H
