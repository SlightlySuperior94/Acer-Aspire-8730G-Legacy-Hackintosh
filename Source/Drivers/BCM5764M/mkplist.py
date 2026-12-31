import plistlib,sys
leo=sys.argv[1]=='leo'
n='BCM5764M'
p={'CFBundleDevelopmentRegion':'English','CFBundleExecutable':n,'CFBundleIdentifier':'org.acer8730g.BCM5764M','CFBundleInfoDictionaryVersion':'6.0','CFBundleName':n,'CFBundlePackageType':'KEXT','CFBundleShortVersionString':'1.0.2','CFBundleSignature':'????','CFBundleVersion':'1.0.2',
'CFBundleGetInfoString':'BCM5764M 1.0.2 (GPL v3, from BCM5722D by Adlan Razalan; chip steps from Linux tg3)',
'IOKitPersonalities':{n:{'CFBundleIdentifier':'org.acer8730g.BCM5764M','IOClass':'org_acer8730g_BCM5764M','IONameMatch':['pci14e4,1684'],'IOProbeScore':-1000,'IOProviderClass':'IOPCIDevice'}},
'OSBundleLibraries':{'com.apple.iokit.IONetworkingFamily':'1.6.1' if leo else '1.8','com.apple.iokit.IOPCIFamily':'2.5' if leo else '2.6',**{'com.apple.kpi.'+k:'9.0' if leo else '10.0' for k in('bsd','iokit','libkern','mach')}},'OSBundleRequired':'Network-Root'}
plistlib.dump(p,open(sys.argv[2],'wb'))
