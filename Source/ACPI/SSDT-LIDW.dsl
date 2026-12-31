/*
 * Acer Aspire 5920G - TEST: lid-open wake. The firmware's lid switch is ICH8M GPIO 6 (GPE 0x16), which sits in the
 * core power well and is dead in S3, and \_SB.LID has no _PRW, so opening the lid cannot wake the machine. The EC
 * stays powered and also watches the lid (EC RAM 0x4C bit 6); its SCI is GPE 0x18 (GPIO 8, resume well).
 * This table names GPE 0x18 as the lid's wake event, so OS X arms it for S3. If the EC raises its SCI when the lid
 * opens, the machine wakes. Side effect to watch for: any other EC event in S3 (power adapter, battery) wakes it too.
 */
DefinitionBlock ("", "SSDT", 2, "ACER", "LIDW", 0x00000001)
{
    External (_SB_.LID_, DeviceObj)
    Scope (\_SB.LID)
    {
        Name (_PRW, Package (0x02)
        {
            0x18,
            0x03
        })
    }
}
