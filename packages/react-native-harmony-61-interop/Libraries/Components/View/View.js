/**
 * [INTEROP-PATCH]
 * This file is a patch for the internal 'View.js' module.
 * It intercepts the 'View' component to add logging and a new prop.
 */
import React from "react";
import RNOHView from '@react-native-oh/react-native-harmony/Libraries/Components/View/View';

const View = React.forwardRef(({ newProp, style, ...props }, ref) => {
  console.log("[INTEROP-PATCH] View")
  const newStyle = {};
  if (newProp === 'active') {
    newStyle.borderColor = 'red';
    newStyle.borderWidth = 2;
    newStyle.backgroundColor = 'gray';
  }

  return (
    <RNOHView {...props} style={[style, newStyle]} ref={ref} />
  );
});

export default View;