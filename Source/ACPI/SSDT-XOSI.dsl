DefinitionBlock ("", "SSDT", 2, "ACER", "XOSI", 0x00002000)
{
    // The DSDT calls to _OSI are renamed to XOSI.
    // Darwin answers none of the Windows strings, so OSYS stayed at 0x07D0.
    // This board shipped with Vista. 0x07D6 is the path the BIOS was written for.
    // Linux is left false so LINX stays off.
    // v2 (13 Nov, multiboot): only macOS gets the emulation; Windows and Linux get the real _OSI answer.
    Method (XOSI, 1, NotSerialized)
    {
        If (LNot (_OSI ("Darwin")))
        {
            Return (_OSI (Arg0))
        }

        If ((Arg0 == "Windows 2001"))
        {
            Return (One)
        }

        If ((Arg0 == "Windows 2001 SP1"))
        {
            Return (One)
        }

        If ((Arg0 == "Windows 2001 SP2"))
        {
            Return (One)
        }

        If ((Arg0 == "Windows 2006"))
        {
            Return (One)
        }

        Return (Zero)
    }
}
