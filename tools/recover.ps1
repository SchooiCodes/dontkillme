# Emergency recovery: restore the verified original Dell charge limits 75/100.
# Uses only the documented, user-verified SetAttribute call. Stop is written
# first so stop-start never drops below 5 when the start is raised.
$i = Get-CimInstance -Namespace root\dcim\sysman\biosattributes -ClassName BIOSAttributeInterface

Invoke-CimMethod -InputObject $i -MethodName SetAttribute -Arguments @{
  AttributeName  = 'CustomChargeStop'
  AttributeValue = '100'
  SecType        = [uint32]0
  SecHandle      = [byte[]]@()
  SecHndCount    = [uint32]0
}

Invoke-CimMethod -InputObject $i -MethodName SetAttribute -Arguments @{
  AttributeName  = 'CustomChargeStart'
  AttributeValue = '75'
  SecType        = [uint32]0
  SecHandle      = [byte[]]@()
  SecHndCount    = [uint32]0
}

Get-CimInstance -Namespace root\dcim\sysman\biosattributes -ClassName IntegerAttribute |
  Where-Object AttributeName -in 'CustomChargeStart','CustomChargeStop' |
  Select-Object AttributeName,CurrentValue
