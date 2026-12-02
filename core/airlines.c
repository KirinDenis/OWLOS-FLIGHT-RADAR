/* the airlines by ICAO's designators, see airlines.h.
 * made from OpenFlights' airline database (https://openflights.org/data.php), under the Open Database
 * License 1.0 (https://opendatacommons.org/licenses/odbl/1-0/), and so under it too.
 * written by tools/AirlineBake, don't edit: AirlineBake airlines.dat core */
#include "airlines.h"

const char AIRLINE_CODE[AIRLINES][3] = {
    {'A','A','A'}, {'A','A','F'}, {'A','A','H'}, {'A','A','L'}, {'A','A','N'}, {'A','A','Q'}, {'A','A','R'}, {'A','A','S'},
    {'A','A','W'}, {'A','A','Y'}, {'A','B','D'}, {'A','B','L'}, {'A','B','Q'}, {'A','B','S'}, {'A','B','Y'}, {'A','C','A'},
    {'A','C','I'}, {'A','C','P'}, {'A','D','E'}, {'A','D','H'}, {'A','D','O'}, {'A','D','R'}, {'A','E','A'}, {'A','E','B'},
    {'A','E','E'}, {'A','E','L'}, {'A','E','R'}, {'A','E','S'}, {'A','E','U'}, {'A','E','W'}, {'A','E','Y'}, {'A','F','G'},
    {'A','F','R'}, {'A','G','V'}, {'A','G','X'}, {'A','H','O'}, {'A','H','Y'}, {'A','I','A'}, {'A','I','C'}, {'A','I','O'},
    {'A','I','Q'}, {'A','I','R'}, {'A','I','Z'}, {'A','J','M'}, {'A','J','X'}, {'A','K','A'}, {'A','K','L'}, {'A','L','K'},
    {'A','L','O'}, {'A','M','C'}, {'A','M','L'}, {'A','M','T'}, {'A','M','U'}, {'A','M','V'}, {'A','M','X'}, {'A','N','A'},
    {'A','N','E'}, {'A','N','G'}, {'A','N','K'}, {'A','N','O'}, {'A','N','T'}, {'A','N','U'}, {'A','N','Z'}, {'A','P','W'},
    {'A','R','D'}, {'A','R','E'}, {'A','R','F'}, {'A','R','G'}, {'A','R','U'}, {'A','S','A'}, {'A','S','D'}, {'A','S','H'},
    {'A','S','L'}, {'A','S','Q'}, {'A','T','C'}, {'A','T','M'}, {'A','U','A'}, {'A','U','B'}, {'A','U','H'}, {'A','U','I'},
    {'A','U','R'}, {'A','U','T'}, {'A','V','A'}, {'A','V','N'}, {'A','W','A'}, {'A','W','E'}, {'A','W','I'}, {'A','W','M'},
    {'A','W','Q'}, {'A','W','U'}, {'A','W','W'}, {'A','X','B'}, {'A','X','C'}, {'A','X','E'}, {'A','X','L'}, {'A','X','M'},
    {'A','X','Z'}, {'A','Z','A'}, {'A','Z','N'}, {'A','Z','U'}, {'A','Z','W'}, {'B','A','G'}, {'B','A','W'}, {'B','B','C'},
    {'B','B','G'}, {'B','B','O'}, {'B','B','R'}, {'B','C','C'}, {'B','C','N'}, {'B','C','S'}, {'B','C','Y'}, {'B','E','E'},
    {'B','E','L'}, {'B','E','R'}, {'B','E','U'}, {'B','G','D'}, {'B','G','Y'}, {'B','H','P'}, {'B','H','S'}, {'B','I','E'},
    {'B','I','H'}, {'B','K','F'}, {'B','K','P'}, {'B','L','F'}, {'B','L','S'}, {'B','L','V'}, {'B','L','X'}, {'B','M','A'},
    {'B','M','I'}, {'B','M','J'}, {'B','M','M'}, {'B','M','R'}, {'B','O','N'}, {'B','O','T'}, {'B','O','V'}, {'B','O','X'},
    {'B','P','A'}, {'B','P','S'}, {'B','Q','B'}, {'B','R','G'}, {'B','R','Q'}, {'B','R','S'}, {'B','R','U'}, {'B','S','A'},
    {'B','S','X'}, {'B','T','A'}, {'B','T','I'}, {'B','T','M'}, {'B','T','Q'}, {'B','T','V'}, {'B','U','B'}, {'B','U','R'},
    {'B','U','U'}, {'B','V','T'}, {'B','W','A'}, {'B','W','G'}, {'B','Z','E'}, {'B','Z','H'}, {'C','A','I'}, {'C','A','L'},
    {'C','A','N'}, {'C','A','P'}, {'C','A','W'}, {'C','A','Y'}, {'C','B','G'}, {'C','C','A'}, {'C','C','B'}, {'C','C','C'},
    {'C','C','G'}, {'C','C','M'}, {'C','D','G'}, {'C','D','N'}, {'C','D','P'}, {'C','E','B'}, {'C','E','L'}, {'C','E','O'},
    {'C','E','S'}, {'C','E','Y'}, {'C','F','E'}, {'C','F','G'}, {'C','G','K'}, {'C','G','P'}, {'C','H','B'}, {'C','H','H'},
    {'C','H','P'}, {'C','H','Q'}, {'C','H','W'}, {'C','I','F'}, {'C','I','M'}, {'C','I','X'}, {'C','J','C'}, {'C','L','H'},
    {'C','L','I'}, {'C','L','J'}, {'C','L','W'}, {'C','L','X'}, {'C','M','I'}, {'C','M','P'}, {'C','N','F'}, {'C','N','O'},
    {'C','O','A'}, {'C','O','E'}, {'C','O','M'}, {'C','P','A'}, {'C','P','N'}, {'C','P','Z'}, {'C','Q','H'}, {'C','Q','N'},
    {'C','R','K'}, {'C','R','L'}, {'C','R','O'}, {'C','S','A'}, {'C','S','C'}, {'C','S','H'}, {'C','S','N'}, {'C','S','X'},
    {'C','S','Z'}, {'C','T','N'}, {'C','U','A'}, {'C','U','B'}, {'C','U','D'}, {'C','V','A'}, {'C','W','K'}, {'C','W','M'},
    {'C','X','A'}, {'C','Y','D'}, {'C','Y','H'}, {'C','Y','P'}, {'C','Z','V'}, {'D','A','H'}, {'D','A','K'}, {'D','A','L'},
    {'D','A','O'}, {'D','A','T'}, {'D','B','K'}, {'D','C','D'}, {'D','E','A'}, {'D','H','I'}, {'D','H','K'}, {'D','J','B'},
    {'D','K','H'}, {'D','L','A'}, {'D','L','H'}, {'D','N','L'}, {'D','N','M'}, {'D','O','A'}, {'D','R','D'}, {'D','R','K'},
    {'D','S','M'}, {'D','S','V'}, {'D','S','Y'}, {'D','T','A'}, {'D','T','R'}, {'D','W','A'}, {'D','W','T'}, {'D','Y','A'},
    {'E','A','A'}, {'E','A','L'}, {'E','A','V'}, {'E','C','A'}, {'E','C','U'}, {'E','D','W'}, {'E','E','A'}, {'E','E','U'},
    {'E','F','A'}, {'E','F','Y'}, {'E','G','F'}, {'E','G','H'}, {'E','G','S'}, {'E','H','N'}, {'E','I','A'}, {'E','I','N'},
    {'E','J','A'}, {'E','L','A'}, {'E','L','C'}, {'E','L','K'}, {'E','L','L'}, {'E','L','O'}, {'E','L','Y'}, {'E','N','J'},
    {'E','N','Y'}, {'E','N','Z'}, {'E','R','O'}, {'E','R','R'}, {'E','R','T'}, {'E','S','K'}, {'E','S','R'}, {'E','T','D'},
    {'E','T','H'}, {'E','U','D'}, {'E','U','V'}, {'E','V','A'}, {'E','V','C'}, {'E','W','G'}, {'E','X','S'}, {'E','Z','A'},
    {'E','Z','E'}, {'E','Z','Y'}, {'F','A','B'}, {'F','B','L'}, {'F','C','A'}, {'F','C','B'}, {'F','C','M'}, {'F','D','B'},
    {'F','D','D'}, {'F','D','X'}, {'F','E','G'}, {'F','F','M'}, {'F','F','T'}, {'F','F','V'}, {'F','H','E'}, {'F','H','I'},
    {'F','I','F'}, {'F','I','N'}, {'F','I','X'}, {'F','J','I'}, {'F','J','M'}, {'F','K','A'}, {'F','L','B'}, {'F','L','G'},
    {'F','L','I'}, {'F','L','T'}, {'F','L','Z'}, {'F','N','A'}, {'F','O','S'}, {'F','O','X'}, {'F','P','T'}, {'F','R','E'},
    {'F','R','F'}, {'F','R','L'}, {'F','T','A'}, {'F','V','M'}, {'F','W','I'}, {'F','W','L'}, {'F','X','I'}, {'F','X','X'},
    {'F','Y','H'}, {'F','Y','J'}, {'F','Z','A'}, {'F','Z','W'}, {'G','A','O'}, {'G','A','P'}, {'G','B','A'}, {'G','B','K'},
    {'G','B','L'}, {'G','C','A'}, {'G','C','R'}, {'G','D','C'}, {'G','D','R'}, {'G','E','C'}, {'G','E','R'}, {'G','F','A'},
    {'G','F','G'}, {'G','F','T'}, {'G','F','Y'}, {'G','H','B'}, {'G','I','A'}, {'G','I','E'}, {'G','I','P'}, {'G','J','S'},
    {'G','L','A'}, {'G','L','G'}, {'G','L','O'}, {'G','M','I'}, {'G','M','R'}, {'G','N','N'}, {'G','O','W'}, {'G','R','L'},
    {'G','S','M'}, {'G','T','A'}, {'G','T','I'}, {'G','U','Y'}, {'G','W','I'}, {'G','W','Y'}, {'G','X','G'}, {'H','A','G'},
    {'H','A','L'}, {'H','A','M'}, {'H','A','Y'}, {'H','B','H'}, {'H','B','R'}, {'H','C','C'}, {'H','C','W'}, {'H','D','A'},
    {'H','E','J'}, {'H','E','R'}, {'H','F','R'}, {'H','H','I'}, {'H','K','E'}, {'H','L','F'}, {'H','L','X'}, {'H','M','R'},
    {'H','N','X'}, {'H','P','Y'}, {'H','R','M'}, {'H','S','K'}, {'H','T','H'}, {'H','V','K'}, {'H','V','N'}, {'H','W','Y'},
    {'H','Y','M'}, {'H','Z','A'}, {'I','A','A'}, {'I','A','C'}, {'I','A','M'}, {'I','A','W'}, {'I','B','B'}, {'I','B','E'},
    {'I','B','K'}, {'I','B','S'}, {'I','B','U'}, {'I','B','X'}, {'I','C','E'}, {'I','C','L'}, {'I','D','S'}, {'I','D','X'},
    {'I','G','O'}, {'I','I','A'}, {'I','I','R'}, {'I','K','A'}, {'I','L','N'}, {'I','M','P'}, {'I','N','E'}, {'I','P','V'},
    {'I','R','A'}, {'I','R','C'}, {'I','R','K'}, {'I','R','M'}, {'I','S','K'}, {'I','S','R'}, {'I','S','S'}, {'I','S','V'},
    {'I','S','W'}, {'I','S','X'}, {'I','T','K'}, {'I','T','X'}, {'I','W','A'}, {'I','W','D'}, {'I','X','O'}, {'I','Y','E'},
    {'J','A','A'}, {'J','A','B'}, {'J','A','F'}, {'J','A','I'}, {'J','A','L'}, {'J','A','S'}, {'J','A','Z'}, {'J','B','A'},
    {'J','B','U'}, {'J','E','F'}, {'J','E','T'}, {'J','E','X'}, {'J','F','U'}, {'J','G','N'}, {'J','J','A'}, {'J','J','P'},
    {'J','K','K'}, {'J','N','A'}, {'J','O','R'}, {'J','O','Y'}, {'J','P','U'}, {'J','R','B'}, {'J','S','A'}, {'J','S','R'},
    {'J','S','T'}, {'J','T','A'}, {'J','T','O'}, {'J','Z','A'}, {'J','Z','R'}, {'K','A','C'}, {'K','A','L'}, {'K','A','P'},
    {'K','B','R'}, {'K','B','Z'}, {'K','C','U'}, {'K','D','A'}, {'K','E','A'}, {'K','E','N'}, {'K','F','R'}, {'K','G','O'},
    {'K','H','K'}, {'K','I','N'}, {'K','I','S'}, {'K','K','K'}, {'K','L','C'}, {'K','L','M'}, {'K','L','S'}, {'K','M','F'},
    {'K','N','D'}, {'K','N','E'}, {'K','O','R'}, {'K','Q','A'}, {'K','R','P'}, {'K','S','Y'}, {'K','S','Z'}, {'K','U','H'},
    {'K','Y','A'}, {'K','Z','K'}, {'K','Z','R'}, {'K','Z','U'}, {'L','A','A'}, {'L','A','J'}, {'L','A','M'}, {'L','A','N'},
    {'L','A','O'}, {'L','A','P'}, {'L','A','V'}, {'L','B','C'}, {'L','B','L'}, {'L','B','T'}, {'L','D','A'}, {'L','F','A'},
    {'L','G','L'}, {'L','G','W'}, {'L','H','N'}, {'L','I','A'}, {'L','I','L'}, {'L','I','X'}, {'L','L','C'}, {'L','M','U'},
    {'L','N','E'}, {'L','N','I'}, {'L','O','C'}, {'L','O','F'}, {'L','O','T'}, {'L','P','E'}, {'L','P','R'}, {'L','R','C'},
    {'L','T','C'}, {'L','T','D'}, {'L','T','E'}, {'L','T','O'}, {'L','T','R'}, {'L','T','U'}, {'L','T','Y'}, {'L','U','R'},
    {'L','X','P'}, {'L','X','R'}, {'L','Z','B'}, {'M','A','A'}, {'M','A','C'}, {'M','A','H'}, {'M','A','I'}, {'M','A','K'},
    {'M','A','L'}, {'M','A','S'}, {'M','A','U'}, {'M','A','V'}, {'M','C','A'}, {'M','C','K'}, {'M','D','A'}, {'M','D','G'},
    {'M','D','L'}, {'M','D','O'}, {'M','D','P'}, {'M','D','V'}, {'M','D','W'}, {'M','E','A'}, {'M','E','P'}, {'M','E','S'},
    {'M','G','L'}, {'M','G','X'}, {'M','I','C'}, {'M','J','G'}, {'M','J','P'}, {'M','J','X'}, {'M','K','D'}, {'M','K','G'},
    {'M','K','U'}, {'M','L','A'}, {'M','L','D'}, {'M','M','M'}, {'M','N','A'}, {'M','N','B'}, {'M','N','O'}, {'M','N','P'},
    {'M','O','N'}, {'M','P','D'}, {'M','P','E'}, {'M','P','H'}, {'M','S','E'}, {'M','S','I'}, {'M','S','R'}, {'M','T','W'},
    {'M','W','A'}, {'M','W','I'}, {'M','X','A'}, {'M','X','D'}, {'M','X','I'}, {'M','X','L'}, {'M','Y','A'}, {'M','Y','D'},
    {'M','Y','P'}, {'M','Y','T'}, {'N','A','K'}, {'N','A','S'}, {'N','A','X'}, {'N','C','F'}, {'N','C','R'}, {'N','D','C'},
    {'N','D','N'}, {'N','E','A'}, {'N','G','B'}, {'N','I','A'}, {'N','I','G'}, {'N','J','S'}, {'N','K','F'}, {'N','K','S'},
    {'N','L','H'}, {'N','L','Y'}, {'N','M','A'}, {'N','M','B'}, {'N','M','I'}, {'N','O','K'}, {'N','S','E'}, {'N','T','J'},
    {'N','T','M'}, {'N','T','W'}, {'N','V','R'}, {'N','W','A'}, {'N','X','B'}, {'N','Y','T'}, {'O','A','B'}, {'O','A','E'},
    {'O','A','I'}, {'O','A','L'}, {'O','A','N'}, {'O','A','R'}, {'O','A','W'}, {'O','B','S'}, {'O','B','T'}, {'O','C','A'},
    {'O','E','A'}, {'O','G','N'}, {'O','H','K'}, {'O','H','Y'}, {'O','L','A'}, {'O','L','S'}, {'O','L','T'}, {'O','M','A'},
    {'O','M','E'}, {'O','N','E'}, {'O','O','M'}, {'O','R','C'}, {'O','T','G'}, {'O','T','J'}, {'O','Z','J'}, {'O','Z','W'},
    {'P','A','L'}, {'P','A','O'}, {'P','B','A'}, {'P','C','O'}, {'P','D','C'}, {'P','D','T'}, {'P','E','C'}, {'P','E','L'},
    {'P','E','N'}, {'P','F','L'}, {'P','G','A'}, {'P','G','T'}, {'P','I','A'}, {'P','I','C'}, {'P','L','I'}, {'P','L','R'},
    {'P','M','T'}, {'P','M','W'}, {'P','N','R'}, {'P','O','E'}, {'P','P','L'}, {'P','P','W'}, {'P','Q','W'}, {'P','R','F'},
    {'P','S','A'}, {'P','S','B'}, {'P','T','B'}, {'P','T','I'}, {'P','U','A'}, {'P','Y','A'}, {'P','Y','B'}, {'Q','A','X'},
    {'Q','F','A'}, {'Q','F','Z'}, {'Q','Q','Q'}, {'Q','T','R'}, {'Q','X','E'}, {'R','A','B'}, {'R','A','C'}, {'R','A','E'},
    {'R','A','M'}, {'R','A','R'}, {'R','A','W'}, {'R','A','Y'}, {'R','B','A'}, {'R','B','G'}, {'R','B','Y'}, {'R','E','A'},
    {'R','E','P'}, {'R','E','U'}, {'R','F','J'}, {'R','I','T'}, {'R','J','A'}, {'R','J','D'}, {'R','K','A'}, {'R','L','A'},
    {'R','L','N'}, {'R','L','X'}, {'R','M','K'}, {'R','N','A'}, {'R','N','E'}, {'R','N','V'}, {'R','N','X'}, {'R','N','Y'},
    {'R','O','N'}, {'R','O','T'}, {'R','P','A'}, {'R','P','B'}, {'R','P','H'}, {'R','P','O'}, {'R','S','H'}, {'R','S','I'},
    {'R','S','P'}, {'R','S','R'}, {'R','S','U'}, {'R','T','E'}, {'R','U','E'}, {'R','U','K'}, {'R','U','S'}, {'R','W','D'},
    {'R','W','W'}, {'R','X','A'}, {'R','X','R'}, {'R','Y','A'}, {'R','Y','N'}, {'R','Y','R'}, {'R','Z','O'}, {'S','A','A'},
    {'S','A','I'}, {'S','A','L'}, {'S','A','S'}, {'S','A','T'}, {'S','A','Y'}, {'S','B','D'}, {'S','B','S'}, {'S','C','E'},
    {'S','C','O'}, {'S','C','W'}, {'S','C','X'}, {'S','D','I'}, {'S','D','R'}, {'S','E','A'}, {'S','E','H'}, {'S','E','J'},
    {'S','E','N'}, {'S','E','U'}, {'S','E','Y'}, {'S','F','J'}, {'S','G','G'}, {'S','G','Y'}, {'S','H','A'}, {'S','H','D'},
    {'S','I','A'}, {'S','I','H'}, {'S','J','O'}, {'S','J','S'}, {'S','J','U'}, {'S','J','Y'}, {'S','K','U'}, {'S','K','V'},
    {'S','K','W'}, {'S','K','X'}, {'S','K','Y'}, {'S','L','I'}, {'S','L','K'}, {'S','L','M'}, {'S','M','J'}, {'S','M','W'},
    {'S','M','X'}, {'S','M','Y'}, {'S','N','B'}, {'S','N','C'}, {'S','N','J'}, {'S','O','A'}, {'S','O','L'}, {'S','O','U'},
    {'S','O','Z'}, {'S','P','I'}, {'S','P','M'}, {'S','Q','C'}, {'S','Q','H'}, {'S','R','B'}, {'S','R','H'}, {'S','R','N'},
    {'S','R','Q'}, {'S','R','Y'}, {'S','S','A'}, {'S','S','V'}, {'S','T','P'}, {'S','T','U'}, {'S','U','D'}, {'S','V','A'},
    {'S','V','G'}, {'S','W','A'}, {'S','W','D'}, {'S','W','M'}, {'S','W','R'}, {'S','W','U'}, {'S','W','V'}, {'S','X','S'},
    {'S','Y','R'}, {'S','Y','X'}, {'S','Z','B'}, {'S','Z','Z'}, {'T','A','E'}, {'T','A','H'}, {'T','A','M'}, {'T','A','N'},
    {'T','A','O'}, {'T','A','P'}, {'T','A','R'}, {'T','A','T'}, {'T','B','Z'}, {'T','C','F'}, {'T','C','G'}, {'T','C','V'},
    {'T','C','W'}, {'T','C','X'}, {'T','D','K'}, {'T','E','Z'}, {'T','F','L'}, {'T','F','N'}, {'T','G','N'}, {'T','G','W'},
    {'T','G','Z'}, {'T','H','A'}, {'T','H','I'}, {'T','H','K'}, {'T','H','S'}, {'T','H','T'}, {'T','H','Y'}, {'T','I','B'},
    {'T','I','L'}, {'T','J','A'}, {'T','J','T'}, {'T','L','A'}, {'T','M','A'}, {'T','N','A'}, {'T','N','M'}, {'T','N','S'},
    {'T','N','U'}, {'T','O','K'}, {'T','O','M'}, {'T','O','S'}, {'T','P','A'}, {'T','R','A'}, {'T','R','K'}, {'T','R','S'},
    {'T','S','C'}, {'T','T','Z'}, {'T','U','A'}, {'T','U','I'}, {'T','U','R'}, {'T','U','S'}, {'T','V','F'}, {'T','V','J'},
    {'T','V','S'}, {'T','W','B'}, {'T','W','D'}, {'T','W','N'}, {'T','X','W'}, {'T','Y','R'}, {'T','Y','S'}, {'U','A','C'},
    {'U','A','E'}, {'U','A','L'}, {'U','A','T'}, {'U','A','Y'}, {'U','B','A'}, {'U','B','D'}, {'U','B','G'}, {'U','C','A'},
    {'U','D','C'}, {'U','D','N'}, {'U','G','X'}, {'U','I','A'}, {'U','J','X'}, {'U','K','M'}, {'U','M','K'}, {'U','P','A'},
    {'U','P','S'}, {'U','R','N'}, {'U','S','A'}, {'U','S','H'}, {'U','T','Y'}, {'U','Z','B'}, {'V','A','X'}, {'V','B','W'},
    {'V','C','V'}, {'V','E','X'}, {'V','F','C'}, {'V','G','N'}, {'V','I','A'}, {'V','I','M'}, {'V','I','R'}, {'V','I','S'},
    {'V','J','C'}, {'V','K','H'}, {'V','K','J'}, {'V','L','E'}, {'V','L','G'}, {'V','L','M'}, {'V','L','O'}, {'V','L','U'},
    {'V','N','P'}, {'V','O','E'}, {'V','O','I'}, {'V','O','O'}, {'V','O','Z'}, {'V','Q','I'}, {'V','R','D'}, {'V','R','N'},
    {'V','S','P'}, {'V','S','V'}, {'V','T','A'}, {'V','T','I'}, {'V','U','E'}, {'V','U','N'}, {'V','V','C'}, {'V','V','M'},
    {'V','V','N'}, {'V','W','A'}, {'W','A','J'}, {'W','A','L'}, {'W','A','U'}, {'W','B','A'}, {'W','E','B'}, {'W','E','N'},
    {'W','F','X'}, {'W','I','F'}, {'W','J','A'}, {'W','L','C'}, {'W','O','A'}, {'W','O','N'}, {'W','O','W'}, {'W','R','C'},
    {'W','S','S'}, {'W','T','A'}, {'W','T','J'}, {'W','V','L'}, {'W','Z','Z'}, {'X','A','N'}, {'X','A','U'}, {'X','A','X'},
    {'X','B','M'}, {'X','E','L'}, {'X','L','A'}, {'X','O','J'}, {'X','P','T'}, {'X','S','R'}, {'Y','C','C'}, {'Y','C','P'},
    {'Y','E','L'}, {'Y','E','P'}, {'Z','C','S'}, {'Z','N','A'}, {'Z','T','F'}, {'Z','X','Y'},
};

const uint16_t AIRLINE_AT[AIRLINES] = {
    0, 17, 28, 43, 61, 80, 91, 107,
    123, 141, 155, 177, 187, 195, 209, 220,
    231, 259, 275, 283, 291, 323, 337, 348,
    359, 375, 386, 409, 423, 432, 450, 460,
    483, 494, 507, 517, 535, 555, 561, 579,
    603, 616, 638, 660, 672, 682, 701, 714,
    733, 761, 771, 782, 795, 805, 818, 829,
    848, 860, 872, 883, 892, 919, 941, 957,
    967, 978, 984, 996, 1018, 1033, 1049, 1059,
    1073, 1084, 1112, 1125, 1146, 1164, 1181, 1204,
    1235, 1256, 1278, 1311, 1323, 1334, 1356, 1370,
    1390, 1408, 1422, 1432, 1450, 1469, 1481, 1490,
    1498, 1520, 1529, 1539, 1544, 1557, 1561, 1577,
    1603, 1625, 1634, 1657, 1669, 1679, 1702, 1710,
    1716, 1734, 1745, 1758, 1773, 1787, 1803, 1814,
    1831, 1853, 1865, 1881, 1887, 1913, 1931, 1945,
    1949, 1957, 1974, 1985, 2010, 2020, 2033, 2060,
    2070, 2093, 2126, 2149, 2160, 2183, 2203, 2231,
    2254, 2271, 2282, 2293, 2304, 2324, 2338, 2350,
    2364, 2393, 2405, 2424, 2435, 2446, 2455, 2473,
    2488, 2503, 2514, 2521, 2536, 2548, 2558, 2590,
    2604, 2629, 2648, 2666, 2684, 2701, 2714, 2737,
    2770, 2793, 2805, 2818, 2836, 2850, 2870, 2885,
    2901, 2919, 2939, 2951, 2979, 2990, 3014, 3025,
    3044, 3060, 3075, 3088, 3097, 3120, 3134, 3144,
    3158, 3179, 3190, 3197, 3212, 3229, 3246, 3262,
    3281, 3300, 3311, 3325, 3340, 3357, 3375, 3399,
    3414, 3432, 3449, 3471, 3490, 3501, 3514, 3531,
    3552, 3568, 3579, 3595, 3610, 3632, 3644, 3657,
    3673, 3689, 3707, 3721, 3728, 3743, 3752, 3760,
    3778, 3795, 3808, 3818, 3841, 3851, 3872, 3883,
    3892, 3906, 3927, 3938, 3959, 3984, 3998, 4013,
    4029, 4041, 4062, 4087, 4107, 4115, 4129, 4161,
    4177, 4203, 4211, 4235, 4247, 4263, 4276, 4309,
    4320, 4328, 4341, 4363, 4375, 4388, 4396, 4418,
    4426, 4436, 4450, 4459, 4470, 4488, 4498, 4509,
    4524, 4543, 4559, 4569, 4577, 4610, 4620, 4629,
    4643, 4659, 4667, 4677, 4688, 4709, 4716, 4733,
    4743, 4759, 4765, 4774, 4782, 4800, 4807, 4813,
    4843, 4855, 4863, 4879, 4891, 4911, 4935, 4958,
    4976, 4993, 5004, 5016, 5027, 5044, 5062, 5074,
    5086, 5097, 5114, 5138, 5162, 5175, 5202, 5214,
    5228, 5249, 5256, 5272, 5292, 5303, 5319, 5336,
    5351, 5362, 5381, 5398, 5414, 5439, 5455, 5486,
    5495, 5522, 5547, 5556, 5585, 5602, 5619, 5638,
    5653, 5674, 5705, 5728, 5737, 5761, 5793, 5800,
    5814, 5827, 5840, 5850, 5861, 5873, 5890, 5899,
    5926, 5944, 5970, 5986, 6001, 6024, 6048, 6063,
    6073, 6084, 6092, 6104, 6126, 6152, 6161, 6168,
    6192, 6208, 6218, 6234, 6254, 6275, 6293, 6310,
    6327, 6346, 6363, 6383, 6399, 6420, 6434, 6450,
    6466, 6499, 6514, 6521, 6535, 6546, 6566, 6580,
    6600, 6616, 6630, 6651, 6660, 6682, 6708, 6729,
    6752, 6761, 6782, 6791, 6801, 6810, 6817, 6827,
    6849, 6863, 6877, 6896, 6911, 6922, 6932, 6948,
    6956, 6975, 6985, 6995, 7007, 7022, 7039, 7047,
    7055, 7071, 7080, 7089, 7101, 7109, 7125, 7134,
    7148, 7156, 7164, 7173, 7181, 7198, 7218, 7239,
    7253, 7269, 7290, 7306, 7322, 7338, 7353, 7364,
    7373, 7392, 7400, 7428, 7445, 7463, 7475, 7495,
    7512, 7529, 7558, 7570, 7579, 7594, 7619, 7637,
    7645, 7653, 7661, 7671, 7685, 7695, 7699, 7715,
    7724, 7733, 7748, 7759, 7779, 7800, 7830, 7839,
    7851, 7864, 7877, 7886, 7904, 7914, 7933, 7943,
    7952, 7959, 7988, 8014, 8044, 8051, 8062, 8078,
    8106, 8115, 8137, 8144, 8166, 8186, 8195, 8197,
    8203, 8214, 8239, 8265, 8277, 8291, 8305, 8321,
    8347, 8359, 8369, 8382, 8389, 8407, 8413, 8433,
    8457, 8481, 8499, 8513, 8530, 8543, 8559, 8577,
    8592, 8609, 8628, 8642, 8661, 8677, 8698, 8715,
    8731, 8755, 8775, 8788, 8805, 8816, 8825, 8837,
    8848, 8864, 8876, 8888, 8918, 8945, 8958, 8964,
    8990, 9007, 9022, 9037, 9047, 9064, 9075, 9084,
    9103, 9128, 9143, 9162, 9174, 9187, 9194, 9201,
    9217, 9242, 9259, 9270, 9277, 9299, 9329, 9348,
    9358, 9384, 9405, 9428, 9437, 9454, 9475, 9491,
    9507, 9530, 9535, 9550, 9562, 9576, 9584, 9591,
    9599, 9623, 9643, 9650, 9669, 9681, 9695, 9721,
    9744, 9773, 9790, 9813, 9837, 9854, 9861, 9876,
    9892, 9913, 9936, 9961, 9970, 9987, 10005, 10033,
    10042, 10052, 10061, 10075, 10091, 10111, 10123, 10138,
    10155, 10175, 10195, 10202, 10226, 10238, 10268, 10301,
    10326, 10344, 10358, 10369, 10386, 10418, 10434, 10442,
    10459, 10466, 10484, 10492, 10508, 10520, 10545, 10565,
    10579, 10603, 10625, 10654, 10664, 10670, 10680, 10697,
    10707, 10714, 10729, 10738, 10752, 10764, 10782, 10791,
    10800, 10816, 10830, 10844, 10863, 10885, 10902, 10923,
    10933, 10952, 10964, 10977, 10990, 11006, 11017, 11029,
    11039, 11050, 11057, 11073, 11088, 11099, 11107, 11121,
    11136, 11158, 11164, 11182, 11190, 11216, 11238, 11249,
    11262, 11272, 11285, 11293, 11303, 11320, 11331, 11347,
    11364, 11375, 11392, 11407, 11425, 11453, 11461, 11480,
    11502, 11528, 11543, 11572, 11588, 11600, 11618, 11636,
    11652, 11658, 11673, 11694, 11707, 11720, 11734, 11746,
    11755, 11764, 11782, 11797, 11808, 11825, 11845, 11860,
    11876, 11895, 11911, 11933, 11942, 11958, 11972, 11984,
    11997, 12005, 12021, 12038, 12050, 12058, 12074, 12090,
    12116, 12133, 12147, 12165, 12184, 12204, 12225, 12242,
    12259, 12272, 12301, 12318, 12343, 12360, 12370, 12388,
    12398, 12424, 12431, 12446, 12466, 12478, 12505, 12519,
    12542, 12550, 12569, 12593, 12618, 12648, 12673, 12681,
    12692, 12713, 12730, 12761, 12779, 12784, 12795, 12808,
    12815, 12823, 12836, 12845, 12856, 12867, 12883, 12898,
    12903, 12924, 12945, 12963, 12980, 12988, 13015, 13035,
    13041, 13058, 13085, 13098, 13126, 13147, 13162, 13179,
    13193, 13218, 13227, 13236, 13254, 13283, 13301, 13311,
    13324, 13338, 13351, 13363, 13374, 13380, 13398, 13415,
    13431, 13443, 13452, 13474, 13481, 13486, 13516, 13533,
    13550, 13561, 13575, 13598, 13627, 13639, 13656, 13676,
    13696, 13705, 13721, 13738, 13767, 13782, 13797, 13816,
    13826, 13838, 13849, 13862, 13870, 13890, 13902, 13915,
    13925, 13938, 13948, 13959, 13973, 13991, 14010, 14016,
    14028, 14037, 14052, 14062, 14085, 14103, 14111, 14135,
    14160, 14172, 14186, 14194, 14210, 14227, 14240, 14250,
    14258, 14273, 14289, 14297, 14305, 14322, 14333, 14348,
    14366, 14371, 14380, 14391, 14403, 14415, 14426, 14439,
    14450, 14453, 14465, 14479, 14496, 14513, 14531, 14547,
    14562, 14583, 14591, 14599, 14611, 14625, 14635, 14649,
    14668, 14689, 14701, 14711, 14728, 14737, 14752, 14761,
    14771, 14783, 14797, 14811, 14817, 14822, 14841, 14855,
    14881, 14892, 14904, 14921, 14950, 14978,
};

const char AIRLINE_NAMES[] =
    "ANSETT AUSTRALIA\0"   /* AAA */
    "AIGLE AZUR\0"   /* AAF */
    "ALOHA AIRLINES\0"   /* AAH */
    "AMERICAN AIRLINES\0"   /* AAL */
    "AMSTERDAM AIRLINES\0"   /* AAN */
    "COPTERLINE\0"   /* AAQ */
    "ASIANA AIRLINES\0"   /* AAR */
    "ASKARI AVIATION\0"   /* AAS */
    "AFRIQIYAH AIRWAYS\0"   /* AAW */
    "ALLEGIANT AIR\0"   /* AAY */
    "AIR ATLANTA ICELANDIC\0"   /* ABD */
    "AIR BUSAN\0"   /* ABL */
    "AIRBLUE\0"   /* ABQ */
    "TRANSWEST AIR\0"   /* ABS */
    "AIR ARABIA\0"   /* ABY */
    "AIR CANADA\0"   /* ACA */
    "AIR CALEDONIE INTERNATIONAL\0"   /* ACI */
    "ASTRAL AVIATION\0"   /* ACP */
    "ADA AIR\0"   /* ADE */
    "AIR ONE\0"   /* ADH */
    "HOKKAIDO INTERNATIONAL AIRLINES\0"   /* ADO */
    "ADRIA AIRWAYS\0"   /* ADR */
    "AIR EUROPA\0"   /* AEA */
    "AERO BENIN\0"   /* AEB */
    "AEGEAN AIRLINES\0"   /* AEE */
    "AIR EUROPE\0"   /* AEL */
    "ALASKA CENTRAL EXPRESS\0"   /* AER */
    "ACES COLOMBIA\0"   /* AES */
    "ASTRAEUS\0"   /* AEU */
    "AEROSVIT AIRLINES\0"   /* AEW */
    "AIR ITALY\0"   /* AEY */
    "ARIANA AFGHAN AIRLINES\0"   /* AFG */
    "AIR FRANCE\0"   /* AFR */
    "AIR GLACIERS\0"   /* AGV */
    "AVIOGENEX\0"   /* AGX */
    "AIR HAMBURG (AHO)\0"   /* AHO */
    "AZERBAIJAN AIRLINES\0"   /* AHY */
    "AVIES\0"   /* AIA */
    "AIR INDIA LIMITED\0"   /* AIC */
    "UNITED STATES AIR FORCE\0"   /* AIO */
    "THAI AIRASIA\0"   /* AIQ */
    "AIRLIFT INTERNATIONAL\0"   /* AIR */
    "ARKIA ISRAEL AIRLINES\0"   /* AIZ */
    "AIR JAMAICA\0"   /* AJM */
    "AIR JAPAN\0"   /* AJX */
    "AIR KOREA CO. LTD.\0"   /* AKA */
    "AIR KIRIBATI\0"   /* AKL */
    "SRILANKAN AIRLINES\0"   /* ALK */
    "ALLEGHENY COMMUTER AIRLINES\0"   /* ALO */
    "AIR MALTA\0"   /* AMC */
    "AIR MALAWI\0"   /* AML */
    "ATA AIRLINES\0"   /* AMT */
    "AIR MACAU\0"   /* AMU */
    "AMC AIRLINES\0"   /* AMV */
    "AEROMEXICO\0"   /* AMX */
    "ALL NIPPON AIRWAYS\0"   /* ANA */
    "AIR NOSTRUM\0"   /* ANE */
    "AIR NIUGINI\0"   /* ANG */
    "AIR NIPPON\0"   /* ANK */
    "AIRNORTH\0"   /* ANO */
    "AIR NORTH CHARTER - CANADA\0"   /* ANT */
    "ANDALUS LINEAS AEREAS\0"   /* ANU */
    "AIR NEW ZEALAND\0"   /* ANZ */
    "ARROW AIR\0"   /* APW */
    "AEROCONDOR\0"   /* ARD */
    "AIRES\0"   /* ARE */
    "AERO FLIGHT\0"   /* ARF */
    "AEROLINEAS ARGENTINAS\0"   /* ARG */
    "ARUBA AIRLINES\0"   /* ARU */
    "ALASKA AIRLINES\0"   /* ASA */
    "AIR SINAI\0"   /* ASD */
    "MESA AIRLINES\0"   /* ASH */
    "AIR SERBIA\0"   /* ASL */
    "ATLANTIC SOUTHEAST AIRLINES\0"   /* ASQ */
    "AIR TANZANIA\0"   /* ATC */
    "AIRLINES OF TASMANIA\0"   /* ATM */
    "AUSTRIAN AIRLINES\0"   /* AUA */
    "AUGSBURG AIRWAYS\0"   /* AUB */
    "ABU DHABI AMIRI FLIGHT\0"   /* AUH */
    "UKRAINE INTERNATIONAL AIRLINES\0"   /* AUI */
    "AURIGNY AIR SERVICES\0"   /* AUR */
    "AUSTRAL LINEAS AEREAS\0"   /* AUT */
    "AVIANCA - AEROVIAS NACIONALES DE\0"   /* AVA */
    "AIR VANUATU\0"   /* AVN */
    "ASIA WINGS\0"   /* AWA */
    "AMERICA WEST AIRLINES\0"   /* AWE */
    "AIR WISCONSIN\0"   /* AWI */
    "ASIAN WINGS AIRWAYS\0"   /* AWM */
    "INDONESIA AIRASIA\0"   /* AWQ */
    "AEROLINE GMBH\0"   /* AWU */
    "AIR WALES\0"   /* AWW */
    "AIR INDIA EXPRESS\0"   /* AXB */
    "INDOCHINA AIRLINES\0"   /* AXC */
    "AIR EXPLORE\0"   /* AXE */
    "AIR EXEL\0"   /* AXL */
    "AIRASIA\0"   /* AXM */
    "AEREONAUTICA MILITARE\0"   /* AXZ */
    "ALITALIA\0"   /* AZA */
    "AMASZONAS\0"   /* AZN */
    "AZUL\0"   /* AZU */
    "AIR ZIMBABWE\0"   /* AZW */
    "DBA\0"   /* BAG */
    "BRITISH AIRWAYS\0"   /* BAW */
    "BIMAN BANGLADESH AIRLINES\0"   /* BBC */
    "BLUEBIRD AIRWAYS (BZ)\0"   /* BBG */
    "FLYBABOO\0"   /* BBO */
    "SANTA BARBARA AIRLINES\0"   /* BBR */
    "BUSINESSAIR\0"   /* BCC */
    "OCEAN AIR\0"   /* BCN */
    "EUROPEAN AIR TRANSPORT\0"   /* BCS */
    "CITYJET\0"   /* BCY */
    "FLYBE\0"   /* BEE */
    "BRUSSELS AIRLINES\0"   /* BEL */
    "AIR BERLIN\0"   /* BER */
    "BATELEUR AIR\0"   /* BEU */
    "AIR BANGLADESH\0"   /* BGD */
    "BINGO AIRWAYS\0"   /* BGY */
    "BELAIR AIRLINES\0"   /* BHP */
    "BAHAMASAIR\0"   /* BHS */
    "AIR MEDITERRANEE\0"   /* BIE */
    "BRITISH INTERNATIONAL\0"   /* BIH */
    "BF-LENTO OY\0"   /* BKF */
    "BANGKOK AIRWAYS\0"   /* BKP */
    "BLUE1\0"   /* BLF */
    "BEARSKIN LAKE AIR SERVICE\0"   /* BLS */
    "BELLVIEW AIRLINES\0"   /* BLV */
    "TUIFLY NORDIC\0"   /* BLX */
    "BMI\0"   /* BMA */
    "BMIBABY\0"   /* BMI */
    "BEMIDJI AIRLINES\0"   /* BMJ */
    "ATLAS BLUE\0"   /* BMM */
    "BRITISH MIDLAND REGIONAL\0"   /* BMR */
    "AIR BOSNA\0"   /* BON */
    "AIR BOTSWANA\0"   /* BOT */
    "BOLIVIANA DE AVIACION (OB)\0"   /* BOV */
    "AEROLOGIC\0"   /* BOX */
    "BLUE PANORAMA AIRLINES\0"   /* BPA */
    "BUDAPEST AIRCRAFT SERVICES/MANX2\0"   /* BPS */
    "BUQUEBUS LINEAS AEREAS\0"   /* BQB */
    "BERING AIR\0"   /* BRG */
    "EL-BURAQ AIR TRANSPORT\0"   /* BRQ */
    "BRAZILIAN AIR FORCE\0"   /* BRS */
    "BELAVIA BELARUSIAN AIRLINES\0"   /* BRU */
    "BLACK STALLION AIRWAYS\0"   /* BSA */
    "BASSAKA AIRLINES\0"   /* BSX */
    "EXPRESSJET\0"   /* BTA */
    "AIR BALTIC\0"   /* BTI */
    "AIR BATUMI\0"   /* BTM */
    "BOUTIQUE AIR (PRIV)\0"   /* BTQ */
    "METRO BATAVIA\0"   /* BTV */
    "AIR BOURBON\0"   /* BUB */
    "AIR BUCHAREST\0"   /* BUR */
    "BAIKOTOVITCHESTRIAN AIRLINES\0"   /* BUU */
    "BERJAYA AIR\0"   /* BVT */
    "CARIBBEAN AIRLINES\0"   /* BWA */
    "BLUE WINGS\0"   /* BWG */
    "BRAZIL AIR\0"   /* BZE */
    "BRIT AIR\0"   /* BZH */
    "CORENDON AIRLINES\0"   /* CAI */
    "CHINA AIRLINES\0"   /* CAL */
    "CREST AVIATION\0"   /* CAN */
    "CANXPLORER\0"   /* CAP */
    "COMAIR\0"   /* CAW */
    "CAYMAN AIRWAYS\0"   /* CAY */
    "GX AIRLINES\0"   /* CBG */
    "AIR CHINA\0"   /* CCA */
    "CARICOM AIRWAYS (BARBADOS) INC.\0"   /* CCB */
    "CCML AIRLINES\0"   /* CCC */
    "CENTRAL CONNECT AIRLINES\0"   /* CCG */
    "CORSE-MEDITERRANEE\0"   /* CCM */
    "SHANDONG AIRLINES\0"   /* CDG */
    "CANADIAN AIRLINES\0"   /* CDN */
    "AERO CONDOR PERU\0"   /* CDP */
    "CEBU PACIFIC\0"   /* CEB */
    "CEIBA INTERCONTINENTAL\0"   /* CEL */
    "COMFORT EXPRESS VIRTUAL CHARTERS\0"   /* CEO */
    "CHINA EASTERN AIRLINES\0"   /* CES */
    "AIR CENTURY\0"   /* CEY */
    "BA CITYFLYER\0"   /* CFE */
    "CONDOR FLUGDIENST\0"   /* CFG */
    "CLICK AIRWAYS\0"   /* CGK */
    "CARGO PLUS AVIATION\0"   /* CGP */
    "WEST AIR CHINA\0"   /* CHB */
    "HAINAN AIRLINES\0"   /* CHH */
    "CONSORCIO AVIAXSA\0"   /* CHP */
    "CHAUTAUQUA AIRLINES\0"   /* CHQ */
    "CHARTER AIR\0"   /* CHW */
    "CB AIRWAYS UK ( INTERLIGING\0"   /* CIF */
    "CIMBER AIR\0"   /* CIM */
    "CITY CONNEXION AIRLINES\0"   /* CIX */
    "COLGAN AIR\0"   /* CJC */
    "LUFTHANSA CITYLINE\0"   /* CLH */
    "CALIMA AVIACION\0"   /* CLI */
    "CELLO AVIATION\0"   /* CLJ */
    "CENTRALWINGS\0"   /* CLW */
    "CARGOLUX\0"   /* CLX */
    "CONTINENTAL MICRONESIA\0"   /* CMI */
    "COPA AIRLINES\0"   /* CMP */
    "CANARYFLY\0"   /* CNF */
    "SAS BRAATHENS\0"   /* CNO */
    "CONTINENTAL AIRLINES\0"   /* COA */
    "COMTEL AIR\0"   /* COE */
    "COMAIR\0"   /* COM */
    "CATHAY PACIFIC\0"   /* CPA */
    "CASPIAN AIRLINES\0"   /* CPN */
    "COMPASS AIRLINES\0"   /* CPZ */
    "SPRING AIRLINES\0"   /* CQH */
    "CHONGQING AIRLINES\0"   /* CQN */
    "HONG KONG AIRLINES\0"   /* CRK */
    "CORSAIRFLY\0"   /* CRL */
    "CROWN AIRWAYS\0"   /* CRO */
    "CZECH AIRLINES\0"   /* CSA */
    "SICHUAN AIRLINES\0"   /* CSC */
    "SHANGHAI AIRLINES\0"   /* CSH */
    "CHINA SOUTHERN AIRLINES\0"   /* CSN */
    "CHOICE AIRWAYS\0"   /* CSX */
    "SHENZHEN AIRLINES\0"   /* CSZ */
    "CROATIA AIRLINES\0"   /* CTN */
    "CHINA UNITED AIRLINES\0"   /* CUA */
    "CUBANA DE AVIACION\0"   /* CUB */
    "AIR CUDLUA\0"   /* CUD */
    "AIR CHATHAMS\0"   /* CVA */
    "COMORES AIRLINES\0"   /* CWK */
    "AIR MARSHALL ISLANDS\0"   /* CWM */
    "XIAMEN AIRLINES\0"   /* CXA */
    "ACCESS AIR\0"   /* CYD */
    "YUNNAN AIRLINES\0"   /* CYH */
    "CYPRUS AIRWAYS\0"   /* CYP */
    "VIA CONECTIA AIRLINES\0"   /* CZV */
    "AIR ALGERIE\0"   /* DAH */
    "FIRST FLYING\0"   /* DAK */
    "DELTA AIR LINES\0"   /* DAL */
    "DAALLO AIRLINES\0"   /* DAO */
    "BRUSSELS AIRLINES\0"   /* DAT */
    "DUBROVNIK AIR\0"   /* DBK */
    "AIR 26\0"   /* DCD */
    "DELTA AEROTAXI\0"   /* DEA */
    "ADAM AIR\0"   /* DHI */
    "DHL AIR\0"   /* DHK */
    "DJIBOUTI AIRLINES\0"   /* DJB */
    "JUNEYAO AIRLINES\0"   /* DKH */
    "AIR DOLOMITI\0"   /* DLA */
    "LUFTHANSA\0"   /* DLH */
    "DUTCH ANTILLES EXPRESS\0"   /* DNL */
    "DENIM AIR\0"   /* DNM */
    "DOMINICANA DE AVIACI\0"   /* DOA */
    "AIR MADRID\0"   /* DRD */
    "DRUK AIR\0"   /* DRK */
    "LAN ARGENTINA\0"   /* DSM */
    "DIRECT AERO SERVICES\0"   /* DSV */
    "DENNIS SKY\0"   /* DSY */
    "TAAG ANGOLA AIRLINES\0"   /* DTA */
    "DAT DANISH AIR TRANSPORT\0"   /* DTR */
    "DENSE AIRWAYS\0"   /* DWA */
    "DARWIN AIRLINE\0"   /* DWT */
    "DYNAMIC AIRWAYS\0"   /* DYA */
    "EASTOK AVIA\0"   /* EAA */
    "EUROPEAN AIR EXPRESS\0"   /* EAL */
    "EASTERN ATLANTIC VIRTUAL\0"   /* EAV */
    "EUROCYPRIA AIRLINES\0"   /* ECA */
    "ECUAVIA\0"   /* ECU */
    "EDELWEISS AIR\0"   /* EDW */
    "EMPRESA ECUATORIANA DE AVIACION\0"   /* EEA */
    "EUROFLY SERVICE\0"   /* EEU */
    "FAR EASTERN AIR TRANSPORT\0"   /* EFA */
    "EASYFLY\0"   /* EFY */
    "AMERICAN EAGLE AIRLINES\0"   /* EGF */
    "BBN-AIRWAYS\0"   /* EGH */
    "EAGLES AIRLINES\0"   /* EGS */
    "EAST HORIZON\0"   /* EHN */
    "EVERGREEN INTERNATIONAL AIRLINES\0"   /* EIA */
    "AER LINGUS\0"   /* EIN */
    "NETJETS\0"   /* EJA */
    "EASTLAND AIR\0"   /* ELA */
    "SMALL PLANET AIRLINES\0"   /* ELC */
    "ELK AIRWAYS\0"   /* ELK */
    "ESTONIAN AIR\0"   /* ELL */
    "EUROLOT\0"   /* ELO */
    "EL AL ISRAEL AIRLINES\0"   /* ELY */
    "ENERJET\0"   /* ENJ */
    "ENVOY AIR\0"   /* ENY */
    "JOTA AVIATION\0"   /* ENZ */
    "SUN D'OR\0"   /* ERO */
    "ERA ALASKA\0"   /* ERR */
    "ERITREAN AIRLINES\0"   /* ERT */
    "SKYEUROPE\0"   /* ESK */
    "EASTAR JET\0"   /* ESR */
    "ETIHAD AIRWAYS\0"   /* ETD */
    "ETHIOPIAN AIRLINES\0"   /* ETH */
    "AIR ITALY EGYPT\0"   /* EUD */
    "EUROPESKY\0"   /* EUV */
    "EVA AIR\0"   /* EVA */
    "COMFORT EXPRESS VIRTUAL CHARTERS\0"   /* EVC */
    "EUROWINGS\0"   /* EWG */
    "JET2.COM\0"   /* EXS */
    "EZNIS AIRWAYS\0"   /* EZA */
    "EASTERN AIRWAYS\0"   /* EZE */
    "EASYJET\0"   /* EZY */
    "FIRST AIR\0"   /* FAB */
    "FLY BRASIL\0"   /* FBL */
    "FIRST CHOICE AIRWAYS\0"   /* FCA */
    "COBALT\0"   /* FCB */
    "FLYBE FINLAND OY\0"   /* FCM */
    "FLY DUBAI\0"   /* FDB */
    "FEEDER AIRLINES\0"   /* FDD */
    "FEDEX\0"   /* FDX */
    "FLYEGYPT\0"   /* FEG */
    "FIREFLY\0"   /* FFM */
    "FRONTIER AIRLINES\0"   /* FFT */
    "FLY540\0"   /* FFV */
    "HELLO\0"   /* FHE */
    "FLYHIGH AIRLINES IRELAND (FH)\0"   /* FHI */
    "AIR FINLAND\0"   /* FIF */
    "FINNAIR\0"   /* FIN */
    "AIRFIX AVIATION\0"   /* FIX */
    "AIR PACIFIC\0"   /* FJI */
    "FLY JAMAICA AIRWAYS\0"   /* FJM */
    "FLYING KANGAROO AIRLINE\0"   /* FKA */
    "GERMAN AIR FORCE - FLB\0"   /* FLB */
    "PINNACLE AIRLINES\0"   /* FLG */
    "ATLANTIC AIRWAYS\0"   /* FLI */
    "FLIGHTLINE\0"   /* FLT */
    "AIR FLORIDA\0"   /* FLZ */
    "NORLANDAIR\0"   /* FNA */
    "FORMOSA AIRLINES\0"   /* FOS */
    "FOX LINHAS AEREAS\0"   /* FOX */
    "FLYPORTUGAL\0"   /* FPT */
    "FREEDOM AIR\0"   /* FRE */
    "FLY FRANCE\0"   /* FRF */
    "FREEDOM AIRLINES\0"   /* FRL */
    "FRONTIER FLYING SERVICE\0"   /* FTA */
    "FLUGFELAG VESTMANNAEYJA\0"   /* FVM */
    "AIR CARAIBES\0"   /* FWI */
    "FLORIDA WEST INTERNATIONAL\0"   /* FWL */
    "AIR ICELAND\0"   /* FXI */
    "FELIX AIRWAYS\0"   /* FXX */
    "FLYHY CARGO AIRLINES\0"   /* FYH */
    "FLYJET\0"   /* FYJ */
    "FUZHOU AIRLINES\0"   /* FZA */
    "FLY AFRICA ZIMBABWE\0"   /* FZW */
    "GOLDEN AIR\0"   /* GAO */
    "AIR PHILIPPINES\0"   /* GAP */
    "GULF AIR BAHRAIN\0"   /* GBA */
    "GABON AIRLINES\0"   /* GBK */
    "GB AIRWAYS\0"   /* GBL */
    "GRAND CRU AIRLINES\0"   /* GCA */
    "TIANJIN AIRLINES\0"   /* GCR */
    "GRAND CHINA AIR\0"   /* GDC */
    "GADAIR EUROPEAN AIRLINES\0"   /* GDR */
    "LUFTHANSA CARGO\0"   /* GEC */
    "GERMAN INTERNATIONAL AIR LINES\0"   /* GER */
    "GULF AIR\0"   /* GFA */
    "GEORGIAN NATIONAL AIRLINES\0"   /* GFG */
    "GULFSTREAM INTERNATIONAL\0"   /* GFT */
    "GREENFLY\0"   /* GFY */
    "GHANA INTERNATIONAL AIRLINES\0"   /* GHB */
    "GARUDA INDONESIA\0"   /* GIA */
    "ELYSIAN AIRLINES\0"   /* GIE */
    "AIR GUINEE EXPRESS\0"   /* GIP */
    "GOJET AIRLINES\0"   /* GJS */
    "GREAT LAKES AIRLINES\0"   /* GLA */
    "AEROLINEAS GALAPAGOS (AEROGAL)\0"   /* GLG */
    "GOL TRANSPORTES AEREOS\0"   /* GLO */
    "GERMANIA\0"   /* GMI */
    "GOLDEN MYANMAR AIRLINES\0"   /* GMR */
    "GEORGIAN INTERNATIONAL AIRLINES\0"   /* GNN */
    "GO AIR\0"   /* GOW */
    "AIR GREENLAND\0"   /* GRL */
    "FLYGLOBESPAN\0"   /* GSM */
    "CITY AIRWAYS\0"   /* GTA */
    "ATLAS AIR\0"   /* GTI */
    "AIR GUYANE\0"   /* GUY */
    "GERMANWINGS\0"   /* GWI */
    "USA3000 AIRLINES\0"   /* GWY */
    "GERMANXL\0"   /* GXG */
    "HAGELAND AVIATION SERVICES\0"   /* HAG */
    "HAWAIIAN AIRLINES\0"   /* HAL */
    "HAITI AMBASSADOR AIRLINES\0"   /* HAM */
    "HAMBURG AIRWAYS\0"   /* HAY */
    "HEBEI AIRLINES\0"   /* HBH */
    "HEBRADRAN AIR SERVICES\0"   /* HBR */
    "HOLIDAYS CZECH AIRLINES\0"   /* HCC */
    "STAR1 AIRLINES\0"   /* HCW */
    "DRAGONAIR\0"   /* HDA */
    "HELLAS JET\0"   /* HEJ */
    "HEX'AIR\0"   /* HER */
    "HELI FRANCE\0"   /* HFR */
    "HAMBURG INTERNATIONAL\0"   /* HHI */
    "HONG KONG EXPRESS AIRWAYS\0"   /* HKE */
    "HAPAGFLY\0"   /* HLF */
    "TUIFLY\0"   /* HLX */
    "NORTH AMERICAN CHARTERS\0"   /* HMR */
    "HANKOOK AIRLINE\0"   /* HNX */
    "HAPPY AIR\0"   /* HPY */
    "HERMES AIRLINES\0"   /* HRM */
    "SKY EUROPE AIRLINES\0"   /* HSK */
    "HELITT LINEAS AEREAS\0"   /* HTH */
    "TURKISH AIR FORCE\0"   /* HVK */
    "VIETNAM AIRLINES\0"   /* HVN */
    "HIGHLAND AIRWAYS\0"   /* HWY */
    "HIMALAYAN AIRLINES\0"   /* HYM */
    "HORIZON AIRLINES\0"   /* HZA */
    "INDONESIAN AIRLINES\0"   /* IAA */
    "INDIAN AIRLINES\0"   /* IAC */
    "AERONAUTICA MILITARE\0"   /* IAM */
    "IRAQI AIRWAYS\0"   /* IAW */
    "BINTER CANARIAS\0"   /* IBB */
    "IBERIA AIRLINES\0"   /* IBE */
    "NORWEGIAN AIR INTERNATIONAL (D8)\0"   /* IBK */
    "IBERIA EXPRESS\0"   /* IBS */
    "INDIGO\0"   /* IBU */
    "IBEX AIRLINES\0"   /* IBX */
    "ICELANDAIR\0"   /* ICE */
    "CAL CARGO AIR LINES\0"   /* ICL */
    "INDONESIA SKY\0"   /* IDS */
    "INDONESA AIR AISA X\0"   /* IDX */
    "INDIGO AIRLINES\0"   /* IGO */
    "AIR INDOCHINE\0"   /* IIA */
    "INAVIA INTERNACIONAL\0"   /* IIR */
    "ITEK AIR\0"   /* IKA */
    "INTERAIR SOUTH AFRICA\0"   /* ILN */
    "HELLENIC IMPERIAL AIRWAYS\0"   /* IMP */
    "INTERNATIONAL EUROPE\0"   /* INE */
    "PARMISS AIRLINES (IPV)\0"   /* IPV */
    "IRAN AIR\0"   /* IRA */
    "IRAN ASEMAN AIRLINES\0"   /* IRC */
    "KISH AIR\0"   /* IRK */
    "MAHAN AIR\0"   /* IRM */
    "INTERSKY\0"   /* ISK */
    "ISRAIR\0"   /* ISR */
    "MERIDIANA\0"   /* ISS */
    "ISLENA DE INVERSIONES\0"   /* ISV */
    "ISLAS AIRWAYS\0"   /* ISW */
    "ISLAND SPIRIT\0"   /* ISX */
    "INTERLINK AIRLINES\0"   /* ITK */
    "IMAIR AIRLINES\0"   /* ITX */
    "APACHE AIR\0"   /* IWA */
    "IBERWORLD\0"   /* IWD */
    "OCEAN AIR CARGO\0"   /* IXO */
    "YEMENIA\0"   /* IYE */
    "JAPAN ASIA AIRWAYS\0"   /* JAA */
    "AIR BAGAN\0"   /* JAB */
    "JETAIRFLY\0"   /* JAF */
    "JET AIRWAYS\0"   /* JAI */
    "JAPAN AIRLINES\0"   /* JAL */
    "JAPAN AIR SYSTEM\0"   /* JAS */
    "JALWAYS\0"   /* JAZ */
    "HELIJET\0"   /* JBA */
    "JETBLUE AIRWAYS\0"   /* JBU */
    "JETFLITE\0"   /* JEF */
    "WIND JET\0"   /* JET */
    "JAL EXPRESS\0"   /* JEX */
    "JET4YOU\0"   /* JFU */
    "JAGSON AIRLINES\0"   /* JGN */
    "JEJU AIR\0"   /* JJA */
    "JETSTAR JAPAN\0"   /* JJP */
    "SPANAIR\0"   /* JKK */
    "JIN AIR\0"   /* JNA */
    "BLUE AIR\0"   /* JOR */
    "JOY AIR\0"   /* JOY */
    "JUPITER AIRLINES\0"   /* JPU */
    "JC ROYAL.BRITANNICA\0"   /* JRB */
    "JETSTAR ASIA AIRWAYS\0"   /* JSA */
    "JUSUR AIRWAYS\0"   /* JSR */
    "JETSTAR AIRWAYS\0"   /* JST */
    "JAPAN TRANSOCEAN AIR\0"   /* JTA */
    "JETTOR AIRLINES\0"   /* JTO */
    "AIR CANADA JAZZ\0"   /* JZA */
    "JAZEERA AIRWAYS\0"   /* JZR */
    "KUWAIT AIRWAYS\0"   /* KAC */
    "KOREAN AIR\0"   /* KAL */
    "CAPE AIR\0"   /* KAP */
    "KORALBLUE AIRLINES\0"   /* KBR */
    "AIR KBZ\0"   /* KBZ */
    "SKYLINE ULASIM TICARET A.S.\0"   /* KCU */
    "KENDELL AIRLINES\0"   /* KDA */
    "KOREA EXPRESS AIR\0"   /* KEA */
    "KENMORE AIR\0"   /* KEN */
    "KINGFISHER AIRLINES\0"   /* KFR */
    "KORONGO AIRLINES\0"   /* KGO */
    "KHARKIV AIRLINES\0"   /* KHK */
    "KINLOSS FLYING TRAINING UNIT\0"   /* KIN */
    "CONTACT AIR\0"   /* KIS */
    "ATLASJET\0"   /* KKK */
    "KLM CITYHOPPER\0"   /* KLC */
    "KLM ROYAL DUTCH AIRLINES\0"   /* KLM */
    "KAL STAR AVIATION\0"   /* KLS */
    "KAM AIR\0"   /* KMF */
    "KAN AIR\0"   /* KND */
    "NAS AIR\0"   /* KNE */
    "AIR KORYO\0"   /* KOR */
    "KENYA AIRWAYS\0"   /* KQA */
    "CARPATAIR\0"   /* KRP */
    "KSY\0"   /* KSY */
    "SUNRISE AIRWAYS\0"   /* KSZ */
    "KUSH AIR\0"   /* KUH */
    "ALGHANIM\0"   /* KYA */
    "AIR KAZAKHSTAN\0"   /* KZK */
    "AIR ASTANA\0"   /* KZR */
    "KUZU AIRLINES CARGO\0"   /* KZU */
    "LIBYAN ARAB AIRLINES\0"   /* LAA */
    "BRITISH MEDITERRANEAN AIRWAYS\0"   /* LAJ */
    "LINHAS A\0"   /* LAM */
    "LATAM CHILE\0"   /* LAN */
    "LAO AIRLINES\0"   /* LAO */
    "TAM MERCOSUR\0"   /* LAP */
    "ALBASTAR\0"   /* LAV */
    "ALBANIAN AIRLINES\0"   /* LBC */
    "LINE BLUE\0"   /* LBL */
    "NOUVEL AIR TUNISIE\0"   /* LBT */
    "LAUDA AIR\0"   /* LDA */
    "AIR ALFA\0"   /* LFA */
    "LUXAIR\0"   /* LGL */
    "LUFTFAHRTGESELLSCHAFT WALTER\0"   /* LGW */
    "EXPRESS ONE INTERNATIONAL\0"   /* LHN */
    "LEEWARD ISLANDS AIR TRANSPORT\0"   /* LIA */
    "FLYLAL\0"   /* LIL */
    "LIONXPRESS\0"   /* LIX */
    "FLYLAL CHARTERS\0"   /* LLC */
    "ALMASRIA UNIVERSAL AIRLINES\0"   /* LMU */
    "AEROLANE\0"   /* LNE */
    "LION MENTARI AIRLINES\0"   /* LNI */
    "LOCAIR\0"   /* LOC */
    "TRANS STATES AIRLINES\0"   /* LOF */
    "LOT POLISH AIRLINES\0"   /* LOT */
    "LAN PERU\0"   /* LPE */
    "L\0"   /* LPR */
    "LACSA\0"   /* LRC */
    "LATCHARTER\0"   /* LTC */
    "SOUTHERN AIRWAYS EXPRESS\0"   /* LTD */
    "LTE INTERNATIONAL AIRWAYS\0"   /* LTE */
    "LTU AUSTRIA\0"   /* LTO */
    "LUFTTRANSPORT\0"   /* LTR */
    "AIR LITUANICA\0"   /* LTU */
    "LIBERTY AIRWAYS\0"   /* LTY */
    "ATLANTIS EUROPEAN AIRWAYS\0"   /* LUR */
    "LAN EXPRESS\0"   /* LXP */
    "AIR LUXOR\0"   /* LXR */
    "BULGARIA AIR\0"   /* LZB */
    "MASAIR\0"   /* MAA */
    "MALTA AIR CHARTER\0"   /* MAC */
    "MALEV\0"   /* MAH */
    "MAURITANIA AIRLINES\0"   /* MAI */
    "MAT MACEDONIAN AIRLINES\0"   /* MAK */
    "MORNINGSTAR AIR EXPRESS\0"   /* MAL */
    "MALAYSIA AIRLINES\0"   /* MAS */
    "AIR MAURITIUS\0"   /* MAU */
    "MALDIVO AIRLINES\0"   /* MAV */
    "MCA AIRLINES\0"   /* MCA */
    "MACAIR AIRLINES\0"   /* MCK */
    "MANDARIN AIRLINES\0"   /* MDA */
    "AIR MADAGASCAR\0"   /* MDG */
    "MANDALA AIRLINES\0"   /* MDL */
    "DOMENICAN AIRLINES\0"   /* MDO */
    "MEDALLION AIR\0"   /* MDP */
    "MOLDAVIAN AIRLINES\0"   /* MDV */
    "MIDWAY AIRLINES\0"   /* MDW */
    "MIDDLE EAST AIRLINES\0"   /* MEA */
    "MIDWEST AIRLINES\0"   /* MEP */
    "MESABA AIRLINES\0"   /* MES */
    "MIAT MONGOLIAN AIRLINES\0"   /* MGL */
    "MONTENEGRO AIRLINES\0"   /* MGX */
    "MINT AIRWAYS\0"   /* MIC */
    "MICHAEL AIRLINES\0"   /* MJG */
    "AIR MAJORO\0"   /* MJP */
    "EUROLINE\0"   /* MJX */
    "MAT AIRWAYS\0"   /* MKD */
    "AIR MEKONG\0"   /* MKG */
    "ISLAND AIR (WP)\0"   /* MKU */
    "40-MILE AIR\0"   /* MLA */
    "AIR MOLDOVA\0"   /* MLD */
    "MYANMAR AIRWAYS INTERNATIONAL\0"   /* MMM */
    "MERPATI NUSANTARA AIRLINES\0"   /* MNA */
    "MNG AIRLINES\0"   /* MNB */
    "MANGO\0"   /* MNO */
    "SPIRIT OF MANILA AIRLINES\0"   /* MNP */
    "MONARCH AIRLINES\0"   /* MON */
    "AIR PLUS COMET\0"   /* MPD */
    "CANADIAN NORTH\0"   /* MPE */
    "MARTINAIR\0"   /* MPH */
    "EGYPTAIR EXPRESS\0"   /* MSE */
    "MOTOR SICH\0"   /* MSI */
    "EGYPTAIR\0"   /* MSR */
    "MAURITANIA AIRWAYS\0"   /* MTW */
    "MIDWEST AIRLINES (EGYPT)\0"   /* MWA */
    "MALAYSIA WINGS\0"   /* MWI */
    "MEXICANA DE AVIACI\0"   /* MXA */
    "MALINDO AIR\0"   /* MXD */
    "MEXICANALINK\0"   /* MXI */
    "MAXAIR\0"   /* MXL */
    "MYFLUG\0"   /* MYA */
    "MAYA ISLAND AIR\0"   /* MYD */
    "MANN YADANARPON AIRLINES\0"   /* MYP */
    "MYTRAVEL AIRWAYS\0"   /* MYT */
    "ARIK NIGER\0"   /* NAK */
    "NASAIR\0"   /* NAS */
    "NORWEGIAN AIR SHUTTLE\0"   /* NAX */
    "NORFOLK COUNTY FLIGHT COLLEGE\0"   /* NCF */
    "NATIONAL AIR CARGO\0"   /* NCR */
    "FLYNORDIC\0"   /* NDC */
    "TRANSPORTES AEREOS CIELOS\0"   /* NDN */
    "NEW ENGLAND AIRLINES\0"   /* NEA */
    "NORDIC GLOBAL AIRLINES\0"   /* NGB */
    "NILE AIR\0"   /* NIA */
    "AERO CONTRACTORS\0"   /* NIG */
    "NATIONAL JET SYSTEMS\0"   /* NJS */
    "BARENTS AIRLINK\0"   /* NKF */
    "SPIRIT AIRLINES\0"   /* NKS */
    "NORWEGIAN LONG HAUL AS\0"   /* NLH */
    "NIKI\0"   /* NLY */
    "NESMA AIRLINES\0"   /* NMA */
    "AIR NAMIBIA\0"   /* NMB */
    "PACIFIC WINGS\0"   /* NMI */
    "NOK AIR\0"   /* NOK */
    "SATENA\0"   /* NSE */
    "NEXTJET\0"   /* NTJ */
    "NORTH AMERICAN AIRLINES\0"   /* NTM */
    "NATIONWIDE AIRLINES\0"   /* NTW */
    "NOVAIR\0"   /* NVR */
    "NORTHWEST AIRLINES\0"   /* NWA */
    "NEXT BRASIL\0"   /* NXB */
    "YETI AIRLINES\0"   /* NYT */
    "ORBIT AIRLINES AZERBAIJAN\0"   /* OAB */
    "OMNI AIR INTERNATIONAL\0"   /* OAE */
    "ORBIT INTERNATIONAL AIRLINES\0"   /* OAI */
    "OLYMPIC AIRLINES\0"   /* OAL */
    "ORBIT ATLANTIC AIRWAYS\0"   /* OAN */
    "ORBIT REGIONAL AIRLINES\0"   /* OAR */
    "HELVETIC AIRWAYS\0"   /* OAW */
    "ORBEST\0"   /* OBS */
    "ORBIT AIRLINES\0"   /* OBT */
    "ASERCA AIRLINES\0"   /* OCA */
    "ORIENT THAI AIRLINES\0"   /* OEA */
    "ORIGIN PACIFIC AIRWAYS\0"   /* OGN */
    "OASIS HONG KONG AIRLINES\0"   /* OHK */
    "ONUR AIR\0"   /* OHY */
    "OVERLAND AIRWAYS\0"   /* OLA */
    "SOL LINEAS AEREAS\0"   /* OLS */
    "OSTFRIESISCHE LUFTTRANSPORT\0"   /* OLT */
    "OMAN AIR\0"   /* OMA */
    "HOMER AIR\0"   /* OME */
    "OCEANAIR\0"   /* ONE */
    "ZOOM AIRLINES\0"   /* OOM */
    "ORCHID AIRLINES\0"   /* ORC */
    "ONE TWO GO AIRLINES\0"   /* OTG */
    "FLY ROMANIA\0"   /* OTJ */
    "OZJET AIRLINES\0"   /* OZJ */
    "SKYWEST AIRLINES\0"   /* OZW */
    "PHILIPPINE AIRLINES\0"   /* PAL */
    "POLYNESIAN AIRLINES\0"   /* PAO */
    "PB AIR\0"   /* PBA */
    "PACIFIC COASTAL AIRLINE\0"   /* PCO */
    "POTOMAC AIR\0"   /* PDC */
    "PIEDMONT AIRLINES (1948-1989)\0"   /* PDT */
    "PACIFIC EAST ASIA CARGO AIRLINES\0"   /* PEC */
    "AEROPELICAN AIR SERVICES\0"   /* PEL */
    "PENINSULA AIRWAYS\0"   /* PEN */
    "PACIFIC FLIER\0"   /* PFL */
    "PORTUGALIA\0"   /* PGA */
    "PEGASUS AIRLINES\0"   /* PGT */
    "PAKISTAN INTERNATIONAL AIRLINES\0"   /* PIA */
    "JETSTAR PACIFIC\0"   /* PIC */
    "AEROPER\0"   /* PLI */
    "NORTHWESTERN AIR\0"   /* PLR */
    "PMTAIR\0"   /* PMT */
    "PARAMOUNT AIRWAYS\0"   /* PMW */
    "PAN AIR\0"   /* PNR */
    "PORTER AIRLINES\0"   /* POE */
    "AIR PEGASUS\0"   /* PPL */
    "ROYAL PHNOM PENH AIRWAYS\0"   /* PPW */
    "PANAM WORLD AIRWAYS\0"   /* PQW */
    "PRECISION AIR\0"   /* PRF */
    "PACIFIC ISLAND AVIATION\0"   /* PSA */
    "SYRIAN PEARL AIRLINES\0"   /* PSB */
    "PASSAREDO TRANSPORTES AEREOS\0"   /* PTB */
    "PRIVATAIR\0"   /* PTI */
    "PLUNA\0"   /* PUA */
    "POUYA AIR\0"   /* PYA */
    "ALL AMERICA BOPY\0"   /* PYB */
    "QATXPRESS\0"   /* QAX */
    "QANTAS\0"   /* QFA */
    "FARS AIR QESHM\0"   /* QFZ */
    "ENTERAIR\0"   /* QQQ */
    "QATAR AIRWAYS\0"   /* QTR */
    "HORIZON AIR\0"   /* QXE */
    "RAINBOW AIR (RAI)\0"   /* RAB */
    "ICAR AIR\0"   /* RAC */
    "REGIONAL\0"   /* RAE */
    "ROYAL AIR MAROC\0"   /* RAM */
    "AIR RAROTONGA\0"   /* RAR */
    "ROYAL AIRWAYS\0"   /* RAW */
    "RAINBOW AIR CANADA\0"   /* RAY */
    "ROYAL BRUNEI AIRLINES\0"   /* RBA */
    "AIR ARABIA EGYPT\0"   /* RBG */
    "VISION AIRLINES (V2)\0"   /* RBY */
    "AER ARANN\0"   /* REA */
    "REGIONAL PARAGUAYA\0"   /* REP */
    "AIR AUSTRAL\0"   /* REU */
    "ROYAL FALCON\0"   /* RFJ */
    "ASIAN SPIRIT\0"   /* RIT */
    "ROYAL JORDANIAN\0"   /* RJA */
    "ROTANA JET\0"   /* RJD */
    "AIR AFRIQUE\0"   /* RKA */
    "AIRLINAIR\0"   /* RLA */
    "AERO LANKA\0"   /* RLN */
    "GO2SKY\0"   /* RLX */
    "SIMRIK AIRLINES\0"   /* RMK */
    "NEPAL AIRLINES\0"   /* RNA */
    "AIR SALONE\0"   /* RNE */
    "ARMAVIA\0"   /* RNV */
    "1TIME AIRLINE\0"   /* RNX */
    "RAINBOW AIR US\0"   /* RNY */
    "NAURU AIR CORPORATION\0"   /* RON */
    "TAROM\0"   /* ROT */
    "REPUBLIC AIRLINES\0"   /* RPA */
    "AEROREP\0"   /* RPB */
    "REPUBLIC EXPRESS AIRLINES\0"   /* RPH */
    "RAINBOW AIR POLYNESIA\0"   /* RPO */
    "AIR SAHARA\0"   /* RSH */
    "AIR SUNSHINE\0"   /* RSI */
    "JET SUITE\0"   /* RSP */
    "AERO-SERVICE\0"   /* RSR */
    "AEROSUR\0"   /* RSU */
    "AERONORTE\0"   /* RTE */
    "RAINBOW AIR EURO\0"   /* RUE */
    "RYANAIR UK\0"   /* RUK */
    "CIRRUS AIRLINES\0"   /* RUS */
    "RWANDAIR EXPRESS\0"   /* RWD */
    "FLY EUROPA\0"   /* RWW */
    "REGIONAL EXPRESS\0"   /* RXA */
    "REXAIR VIRTUEL\0"   /* RXR */
    "RYAN AIR SERVICES\0"   /* RYA */
    "RYAN INTERNATIONAL AIRLINES\0"   /* RYN */
    "RYANAIR\0"   /* RYR */
    "SATA INTERNATIONAL\0"   /* RZO */
    "SOUTH AFRICAN AIRWAYS\0"   /* SAA */
    "SHAHEEN AIR INTERNATIONAL\0"   /* SAI */
    "SPIKE AIRLINES\0"   /* SAL */
    "SCANDINAVIAN AIRLINES SYSTEM\0"   /* SAS */
    "SATA AIR ACORES\0"   /* SAT */
    "SCOTAIRWAYS\0"   /* SAY */
    "SNOWBIRD AIRLINES\0"   /* SBD */
    "SEABORNE AIRLINES\0"   /* SBS */
    "SCENIC AIRLINES\0"   /* SCE */
    "SCOOT\0"   /* SCO */
    "MALMO AVIATION\0"   /* SCW */
    "SUN COUNTRY AIRLINES\0"   /* SCX */
    "SAN DIMA AIR\0"   /* SDI */
    "CITY AIRLINE\0"   /* SDR */
    "SOUTHEAST AIR\0"   /* SEA */
    "SKY EXPRESS\0"   /* SEH */
    "SPICEJET\0"   /* SEJ */
    "SEVENAIR\0"   /* SEN */
    "XL AIRWAYS FRANCE\0"   /* SEU */
    "AIR SEYCHELLES\0"   /* SEY */
    "STAR FLYER\0"   /* SFJ */
    "SENEGAL AIRLINES\0"   /* SGG */
    "SKAGWAY AIR SERVICE\0"   /* SGY */
    "SHARP AIRLINES\0"   /* SHA */
    "SAHARA AIRLINES\0"   /* SHD */
    "SINGAPORE AIRLINES\0"   /* SIA */
    "SKYNET AIRLINES\0"   /* SIH */
    "SPRING AIRLINES JAPAN\0"   /* SJO */
    "SOUTHJET\0"   /* SJS */
    "SKYJET AIRLINES\0"   /* SJU */
    "SRIWIJAYA AIR\0"   /* SJY */
    "SKY AIRLINE\0"   /* SKU */
    "SKY REGIONAL\0"   /* SKV */
    "SKYWEST\0"   /* SKW */
    "SKYWAYS EXPRESS\0"   /* SKX */
    "SKYMARK AIRLINES\0"   /* SKY */
    "AEROLITORAL\0"   /* SLI */
    "SILKAIR\0"   /* SLK */
    "SURINAM AIRWAYS\0"   /* SLM */
    "AVIENT AVIATION\0"   /* SMJ */
    "CARPATAIR FLIGHT TRAINING\0"   /* SMW */
    "ALITALIA EXPRESS\0"   /* SMX */
    "SAMA AIRLINES\0"   /* SMY */
    "STERLING AIRLINES\0"   /* SNB */
    "AIR CARGO CARRIERS\0"   /* SNC */
    "SKYNET ASIA AIRWAYS\0"   /* SNJ */
    "SOUTHERN AIR CHARTER\0"   /* SOA */
    "SOLOMON AIRLINES\0"   /* SOL */
    "SOUTHERN AIRWAYS\0"   /* SOU */
    "SAT AIRLINES\0"   /* SOZ */
    "SOUTH PACIFIC ISLAND AIRWAYS\0"   /* SPI */
    "AIR SAINT PIERRE\0"   /* SPM */
    "SINGAPORE AIRLINES CARGO\0"   /* SQC */
    "SEAPORT AIRLINES\0"   /* SQH */
    "SOLAR AIR\0"   /* SRB */
    "SIEM REAP AIRWAYS\0"   /* SRH */
    "SPRINTAIR\0"   /* SRN */
    "SOUTH EAST ASIAN AIRLINES\0"   /* SRQ */
    "VIAAIR\0"   /* SRY */
    "ALL AMERICA US\0"   /* SSA */
    "SKYSERVICE AIRLINES\0"   /* SSV */
    "STP AIRWAYS\0"   /* STP */
    "SERVICIOS DE TRANSPORTES A\0"   /* STU */
    "SUDAN AIRWAYS\0"   /* SUD */
    "SAUDI ARABIAN AIRLINES\0"   /* SVA */
    "SVG AIR\0"   /* SVG */
    "SOUTHWEST AIRLINES\0"   /* SWA */
    "SOUTHERN WINDS AIRLINES\0"   /* SWD */
    "SKY ANGKOR AIRLINES (ZA)\0"   /* SWM */
    "SWISS INTERNATIONAL AIR LINES\0"   /* SWR */
    "SWISS EUROPEAN AIR LINES\0"   /* SWU */
    "SWE FLY\0"   /* SWV */
    "SUNEXPRESS\0"   /* SXS */
    "SYRIAN ARAB AIRLINES\0"   /* SYR */
    "SKYWALK AIRLINES\0"   /* SYX */
    "AEROLINEAS HEREDAS SANTA MARIA\0"   /* SZB */
    "SUR LINEAS AEREAS\0"   /* SZZ */
    "TAME\0"   /* TAE */
    "AIR MOOREA\0"   /* TAH */
    "LATAM BRASIL\0"   /* TAM */
    "ZANAIR\0"   /* TAN */
    "AEROMAR\0"   /* TAO */
    "TAP PORTUGAL\0"   /* TAP */
    "TUNISAIR\0"   /* TAR */
    "GRUPO TACA\0"   /* TAT */
    "TRASBRASIL\0"   /* TBZ */
    "SHUTTLE AMERICA\0"   /* TCF */
    "THAI AIR CARGO\0"   /* TCG */
    "TACV\0"   /* TCV */
    "THOMAS COOK AIRLINES\0"   /* TCW */
    "THOMAS COOK AIRLINES\0"   /* TCX */
    "TRANSAVIA DENMARK\0"   /* TDK */
    "TEZ JET AIRLINES\0"   /* TEZ */
    "ARKEFLY\0"   /* TFL */
    "NORWEGIAN AVIATION COLLEGE\0"   /* TFN */
    "TRIGANA AIR SERVICE\0"   /* TGN */
    "SCOOT\0"   /* TGW */
    "GEORGIAN AIRWAYS\0"   /* TGZ */
    "THAI AIRWAYS INTERNATIONAL\0"   /* THA */
    "TRANSHOLDING\0"   /* THI */
    "TURK HAVA KURUMU HAVA TAKSI\0"   /* THK */
    "TRANSBRASIL AIRLINES\0"   /* THS */
    "AIR TAHITI NUI\0"   /* THT */
    "TURKISH AIRLINES\0"   /* THY */
    "TRIP LINHAS A\0"   /* TIB */
    "TAJIKISTAN INTERNATIONAL\0"   /* TIL */
    "T.J. AIR\0"   /* TJA */
    "TWIN JET\0"   /* TJT */
    "TRANSLIFT AIRWAYS\0"   /* TLA */
    "TRANS MEDITERRANEAN AIRLINES\0"   /* TMA */
    "TRANSASIA AIRWAYS\0"   /* TNA */
    "TIARA AIR\0"   /* TNM */
    "TRANSILVANIA\0"   /* TNS */
    "TRANSNUSA AIR\0"   /* TNU */
    "AIRLINES PNG\0"   /* TOK */
    "TUI AIRWAYS\0"   /* TOM */
    "TROPIC AIR\0"   /* TOS */
    "TAMPA\0"   /* TPA */
    "TRANSAVIA HOLLAND\0"   /* TRA */
    "TURKUAZ AIRLINES\0"   /* TRK */
    "AIRTRAN AIRWAYS\0"   /* TRS */
    "AIR TRANSAT\0"   /* TSC */
    "TRANSAIR\0"   /* TTZ */
    "TURKMENISTAN AIRLINES\0"   /* TUA */
    "TUIFLY\0"   /* TUI */
    "ATUR\0"   /* TUR */
    "ABSA - AEROLINHAS BRASILEIRAS\0"   /* TUS */
    "TRANSAVIA FRANCE\0"   /* TVF */
    "THAI VIETJET AIR\0"   /* TVJ */
    "SMARTWINGS\0"   /* TVS */
    "TWAY AIRLINES\0"   /* TWB */
    "TURKISH WINGS DOMESTIC\0"   /* TWD */
    "AVIALEASING AVIATION COMPANY\0"   /* TWN */
    "TEXAS WINGS\0"   /* TXW */
    "TYROLEAN AIRWAYS\0"   /* TYR */
    "TRANSHOLDING SYSTEM\0"   /* TYS */
    "UNITED AIR CHARTERS\0"   /* UAC */
    "EMIRATES\0"   /* UAE */
    "UNITED AIRLINES\0"   /* UAL */
    "UKRAINE ATLANTIC\0"   /* UAT */
    "UNIVERSITY OF BIRMINGHAM AIR\0"   /* UAY */
    "MYANMA AIRWAYS\0"   /* UBA */
    "UNITED AIRWAYS\0"   /* UBD */
    "US-BANGLA AIRLINES\0"   /* UBG */
    "COMMUTAIR\0"   /* UCA */
    "DONBASSAERO\0"   /* UDC */
    "DNIPROAVIA\0"   /* UDN */
    "EAST AFRICAN\0"   /* UGX */
    "UNI AIR\0"   /* UIA */
    "ATLASGLOBAL UKRAINE\0"   /* UJX */
    "UM AIRLINES\0"   /* UKM */
    "YUZHMASHAVIA\0"   /* UMK */
    "AIR FOYLE\0"   /* UPA */
    "UPS AIRLINES\0"   /* UPS */
    "TURAN AIR\0"   /* URN */
    "US AIRWAYS\0"   /* USA */
    "US HELICOPTER\0"   /* USH */
    "ALLIANCE AIRLINES\0"   /* UTY */
    "UZBEKISTAN AIRWAYS\0"   /* UZB */
    "V AIR\0"   /* VAX */
    "AIR BURKINA\0"   /* VBW */
    "CONVIASA\0"   /* VCV */
    "VIRGIN EXPRESS\0"   /* VEX */
    "VASCO AIR\0"   /* VFC */
    "VIRGIN NIGERIA AIRWAYS\0"   /* VGN */
    "VIA LINEAS AEREAS\0"   /* VIA */
    "AIR VIA\0"   /* VIM */
    "VIRGIN ATLANTIC AIRWAYS\0"   /* VIR */
    "VISION AIR INTERNATIONAL\0"   /* VIS */
    "VIETJET AIR\0"   /* VJC */
    "VIKING HELLAS\0"   /* VKH */
    "VICKJET\0"   /* VKJ */
    "VOLARE AIRLINES\0"   /* VLE */
    "VUELING AIRLINES\0"   /* VLG */
    "VLM AIRLINES\0"   /* VLM */
    "VARIG LOG\0"   /* VLO */
    "VALUAIR\0"   /* VLU */
    "VIRGIN PACIFIC\0"   /* VNP */
    "VOLOTEA AIRWAYS\0"   /* VOE */
    "VOLARIS\0"   /* VOI */
    "VOLOTEA\0"   /* VOO */
    "VIRGIN AUSTRALIA\0"   /* VOZ */
    "FLYME (VP)\0"   /* VQI */
    "VIRGIN AMERICA\0"   /* VRD */
    "VRG LINHAS AEREAS\0"   /* VRN */
    "VASP\0"   /* VSP */
    "SCAT AIR\0"   /* VSV */
    "AIR TAHITI\0"   /* VTA */
    "AIR VISTARA\0"   /* VTI */
    "AD AVIATION\0"   /* VUE */
    "AIR IVOIRE\0"   /* VUN */
    "VIVACOLOMBIA\0"   /* VVC */
    "VIVA MACAU\0"   /* VVM */
    "88\0"   /* VVN */
    "VIRGINWINGS\0"   /* VWA */
    "AIRASIA JAPAN\0"   /* WAJ */
    "WESTERN AIRLINES\0"   /* WAL */
    "WIZZ AIR UKRAINE\0"   /* WAU */
    "FINNCOMM AIRLINES\0"   /* WBA */
    "WEBJET LINHAS A\0"   /* WEB */
    "WESTJET ENCORE\0"   /* WEN */
    "WESTFALIA EXPRESS VA\0"   /* WFX */
    "WIDEROE\0"   /* WIF */
    "WESTJET\0"   /* WJA */
    "WELCOME AIR\0"   /* WLC */
    "WORLD AIRWAYS\0"   /* WOA */
    "WINGS AIR\0"   /* WON */
    "AIR SOUTHWEST\0"   /* WOW */
    "WIND ROSE AVIATION\0"   /* WRC */
    "WORLD SCALE AIRLINES\0"   /* WSS */
    "AFRICA WEST\0"   /* WTA */
    "WHITEJETS\0"   /* WTJ */
    "WIZZ AIR HUNGARY\0"   /* WVL */
    "WIZZ AIR\0"   /* WZZ */
    "SOUTHJET CARGO\0"   /* XAN */
    "XAIR USA\0"   /* XAU */
    "AIRASIA X\0"   /* XAX */
    "CBM AMERICA\0"   /* XBM */
    "EXCEL CHARTER\0"   /* XEL */
    "EXCEL AIRWAYS\0"   /* XLA */
    "XOJET\0"   /* XOJ */
    "XPTO\0"   /* XPT */
    "EXECUTIVE AIRSHARE\0"   /* XSR */
    "CIEL CANADIEN\0"   /* YCC */
    "CANADIAN NATIONAL AIRWAYS\0"   /* YCP */
    "YELLOWTAIL\0"   /* YEL */
    "YES AIRWAYS\0"   /* YEP */
    "SOUTHJET CONNECT\0"   /* ZCS */
    "ZENITH INTERNATIONAL AIRLINE\0"   /* ZNA */
    "MONGOLIAN INTERNATIONAL AIR\0"   /* ZTF */
    "JAPAN REGIO\0"   /* ZXY */
    ;
