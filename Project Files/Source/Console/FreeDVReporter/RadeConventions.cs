// Copyright (C) 2026 Christos Nikolaou (SV1EIA)
// Christos Nikolaou can be reached by email at : sv1eia@gmail.com
//
// This program is free software; you can redistribute it and/or
// modify it under the terms of the GNU General Public License
// as published by the Free Software Foundation; either version 2
// of the License, or (at your option) any later version.
//
// This program is distributed in the hope that it will be useful,
// but WITHOUT ANY WARRANTY; without even the implied warranty of
// MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
// GNU General Public License for more details.

using System.Text.RegularExpressions;

namespace Thetis.FreeDVReporter
{
    /* Operating conventions shared by the RADE setup handlers, the MOX
     * handling and the FreeDV Reporter. */
    public static class RadeConventions
    {
        /* Mode for a RADE signal on a frequency.
         *   Another station's reported sideband ("USB" / "LSB") wins if given.
         *   V2: upper sideband on every band.
         *   V1: the analog voice convention -- lower sideband below 10 MHz,
         *       except 60 m, and upper sideband from 10 MHz up. */
        public static DSPMode ModeFor(double mhz, bool v2, string sideband = "")
        {
            if (sideband == "USB") return DSPMode.DIGU;
            if (sideband == "LSB") return DSPMode.DIGL;
            if (v2) return DSPMode.DIGU;
            if (mhz >= 5.0 && mhz < 5.5) return DSPMode.DIGU;
            return mhz < 10.0 ? DSPMode.DIGL : DSPMode.DIGU;
        }

        /* Sideband as the FreeDV Reporter expects it; "" for modes that are
         * not on one sideband. */
        public static string SidebandOf(DSPMode mode)
        {
            switch (mode)
            {
                case DSPMode.USB:
                case DSPMode.DIGU:
                    return "USB";
                case DSPMode.LSB:
                case DSPMode.DIGL:
                    return "LSB";
                default:
                    return "";
            }
        }

        /* Callsign format the FreeDV Reporter accepts, with an optional prefix
         * and suffix (e.g. SV9/SV1EIA/P).  The whole text has to match: \z, not
         * $, which would also allow a trailing newline. */
        private static readonly Regex _callsign = new Regex(
            @"\A([A-Za-z0-9]+/)?[A-Za-z0-9]{1,3}[0-9][A-Za-z0-9]*[A-Za-z](/[A-Za-z0-9]+)?\z",
            RegexOptions.CultureInvariant);

        public static bool IsCallsign(string text)
        {
            return !string.IsNullOrEmpty(text) && _callsign.IsMatch(text);
        }
    }
}
