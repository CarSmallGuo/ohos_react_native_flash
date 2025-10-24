
import { HspRNPage } from './HspRNPage'

@Entry
@Component
struct RNHsp {
  @Builder
  build(){
    Column() {
      HspRNPage()
    }
  }
}
